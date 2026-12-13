#include <stdio.h>
#include "../kernel/sync_examples.h"
static int fails;
#define CHECK(x,m) do{if(x==0)printf("  ok    %s\n",m);else{printf("  FAIL  %s\n",m);fails++;}}while(0)
int main(void){
 puts("Peterson's two-process mutual exclusion"); CHECK(sync_peterson_demo(20000),"critical-section counter is exact");
 puts("test-and-set spin lock"); CHECK(sync_test_and_set_demo(20000),"atomic lock protects shared counter");
 puts("Lamport bakery algorithm"); CHECK(sync_bakery_demo(20000),"ticket ordering protects shared counter");
 puts("bounded producer-consumer buffer"); CHECK(sync_producer_consumer_demo(1000),"consumer receives every produced item exactly once");
 puts("readers-writers"); CHECK(sync_readers_writers_demo(4,500),"concurrent readers and exclusive writers complete consistently");
 puts("dining philosophers"); CHECK(sync_dining_philosophers_demo(1000),"five philosophers complete meals without deadlock");
 printf(fails?"\n%d FAILED\n":"\nall ok\n",fails);return fails!=0;
}
