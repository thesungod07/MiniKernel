#ifndef SYNC_EXAMPLES_H
#define SYNC_EXAMPLES_H

int sync_peterson_demo(int iterations);
int sync_test_and_set_demo(int iterations);
int sync_bakery_demo(int iterations);
int sync_producer_consumer_demo(int items);
int sync_readers_writers_demo(int readers, int writes);
int sync_dining_philosophers_demo(int meals_each);

#endif
