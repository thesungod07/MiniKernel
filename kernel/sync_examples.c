#include "sync_examples.h"
#include <pthread.h>
#include <stdatomic.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct { atomic_int flag[2], turn; long counter; int iterations; } peterson_t;
static void peterson_lock(peterson_t *s, int id) {
    int other = 1 - id;
    atomic_store(&s->flag[id], 1); atomic_store(&s->turn, other);
    while (atomic_load(&s->flag[other]) && atomic_load(&s->turn) == other) { }
}
static void *peterson_worker(void *arg) {
    intptr_t id = (intptr_t)((void **)arg)[1]; peterson_t *s = ((peterson_t **)arg)[0];
    for (int i=0;i<s->iterations;i++) { peterson_lock(s,(int)id); s->counter++; atomic_store(&s->flag[id],0); }
    return NULL;
}
int sync_peterson_demo(int n) {
    peterson_t s = { .iterations=n }; pthread_t t[2]; void *a[2][2]={{&s,(void *)0},{&s,(void *)1}};
    for(int i=0;i<2;i++) if(pthread_create(&t[i],0,peterson_worker,a[i])) return -1;
    for (int i = 0; i < 2; i++) pthread_join(t[i], 0);
    return s.counter == 2L * n ? 0 : -1;
}

typedef struct { atomic_flag lock; long counter; int iterations; } tas_t;
static void *tas_worker(void *arg) { tas_t *s=arg; for(int i=0;i<s->iterations;i++){ while(atomic_flag_test_and_set_explicit(&s->lock,memory_order_acquire)){} s->counter++; atomic_flag_clear_explicit(&s->lock,memory_order_release);} return NULL; }
int sync_test_and_set_demo(int n) { tas_t s={.counter=0,.iterations=n}; atomic_flag_clear(&s.lock); pthread_t t[2]; for(int i=0;i<2;i++) if(pthread_create(&t[i],0,tas_worker,&s)) return -1; for(int i=0;i<2;i++) pthread_join(t[i],0); return s.counter==2L*n?0:-1; }

typedef struct { atomic_int choosing[2], number[2]; long counter; int iterations; } bakery_t;
static void bakery_lock(bakery_t *s,int id){ int o=1-id; atomic_store(&s->choosing[id],1); int mine=atomic_load(&s->number[o])+1; atomic_store(&s->number[id],mine); atomic_store(&s->choosing[id],0); while(atomic_load(&s->choosing[o])){} int other; while((other=atomic_load(&s->number[o])) && (other<mine || (other==mine && o<id))){} }
static void *bakery_worker(void *arg){ void **a=arg; bakery_t *s=a[0]; int id=(int)(intptr_t)a[1]; for(int i=0;i<s->iterations;i++){ bakery_lock(s,id); s->counter++; atomic_store(&s->number[id],0);} return NULL; }
int sync_bakery_demo(int n){ bakery_t s={.iterations=n}; pthread_t t[2]; void *a[2][2]={{&s,(void *)0},{&s,(void *)1}}; for(int i=0;i<2;i++) if(pthread_create(&t[i],0,bakery_worker,a[i])) return -1; for(int i=0;i<2;i++) pthread_join(t[i],0); return s.counter==2L*n?0:-1; }

typedef struct { sem_t empty,full; pthread_mutex_t m; int buf[8],in,out,items,sum; } pc_t;
static void *producer(void *arg){ pc_t*s=arg; for(int i=1;i<=s->items;i++){sem_wait(&s->empty);pthread_mutex_lock(&s->m);s->buf[s->in]=i;s->in=(s->in+1)%8;pthread_mutex_unlock(&s->m);sem_post(&s->full);} return 0; }
static void *consumer(void *arg){pc_t*s=arg;for(int i=0;i<s->items;i++){sem_wait(&s->full);pthread_mutex_lock(&s->m);s->sum+=s->buf[s->out];s->out=(s->out+1)%8;pthread_mutex_unlock(&s->m);sem_post(&s->empty);}return 0;}
int sync_producer_consumer_demo(int n){if(n<0)return -1;pc_t s={.items=n};pthread_t p,c;if(sem_init(&s.empty,0,8)||sem_init(&s.full,0,0)||pthread_mutex_init(&s.m,0))return -1;if(pthread_create(&p,0,producer,&s)||pthread_create(&c,0,consumer,&s))return -1;pthread_join(p,0);pthread_join(c,0);sem_destroy(&s.empty);sem_destroy(&s.full);pthread_mutex_destroy(&s.m);return s.sum==n*(n+1)/2?0:-1;}

typedef struct {pthread_mutex_t m;pthread_cond_t can_read,can_write;int readers,waiting_writers,writer;int value,errors,writes;} rw_t;
static void *rw_reader(void *arg){rw_t*s=arg;for(int i=0;i<200;i++){pthread_mutex_lock(&s->m);while(s->writer||s->waiting_writers)pthread_cond_wait(&s->can_read,&s->m);s->readers++;int v=s->value;if(v<0)s->errors++;s->readers--;if(!s->readers)pthread_cond_signal(&s->can_write);pthread_mutex_unlock(&s->m);}return 0;}
static void *rw_writer(void *arg){rw_t*s=arg;for(int i=0;i<s->writes;i++){pthread_mutex_lock(&s->m);s->waiting_writers++;while(s->writer||s->readers)pthread_cond_wait(&s->can_write,&s->m);s->waiting_writers--;s->writer=1;s->value++;s->writer=0;pthread_cond_broadcast(&s->can_write);pthread_cond_broadcast(&s->can_read);pthread_mutex_unlock(&s->m);}return 0;}
int sync_readers_writers_demo(int readers,int writes){if(readers<1||writes<0)return -1;rw_t s={.writes=writes};pthread_mutex_init(&s.m,0);pthread_cond_init(&s.can_read,0);pthread_cond_init(&s.can_write,0);pthread_t *r=calloc((size_t)readers,sizeof *r),w;if(!r)return -1;for(int i=0;i<readers;i++)if(pthread_create(&r[i],0,rw_reader,&s))return -1;if(pthread_create(&w,0,rw_writer,&s))return -1;for(int i=0;i<readers;i++)pthread_join(r[i],0);pthread_join(w,0);free(r);pthread_mutex_destroy(&s.m);pthread_cond_destroy(&s.can_read);pthread_cond_destroy(&s.can_write);return s.value==writes&&s.errors==0?0:-1;}

typedef struct {sem_t fork[5];int meals;atomic_int completed;} dp_t;
static void *philosopher(void *arg){intptr_t id=(intptr_t)((void **)arg)[1];dp_t*s=((dp_t **)arg)[0];int left=(int)id,right=((int)id+1)%5;int first=left<right?left:right,second=left<right?right:left;for(int i=0;i<s->meals;i++){sem_wait(&s->fork[first]);sem_wait(&s->fork[second]);atomic_fetch_add(&s->completed,1);sem_post(&s->fork[second]);sem_post(&s->fork[first]);}return 0;}
int sync_dining_philosophers_demo(int n){if(n<0)return -1;dp_t s={.meals=n};pthread_t t[5];void *a[5][2];for(int i=0;i<5;i++){sem_init(&s.fork[i],0,1);a[i][0]=&s;a[i][1]=(void *)(intptr_t)i;}for(int i=0;i<5;i++)if(pthread_create(&t[i],0,philosopher,a[i]))return -1;for(int i=0;i<5;i++)pthread_join(t[i],0);for(int i=0;i<5;i++)sem_destroy(&s.fork[i]);return atomic_load(&s.completed)==5*n?0:-1;}
