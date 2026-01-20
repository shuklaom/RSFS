/*
    Allocation of data block, data block bitmaps and mutex to guard M.E. access; 
    routines for managing them.
*/

#include "def.h"

void *data_blocks[BLOCK_SIZE];
int data_bitmap[NUM_DBLOCKS];
pthread_mutex_t data_bitmap_mutex;

/*
    To allocate an empty data block and return the return the block-number; 
    if no free data block is available, return -1.
*/
int allocate_data_block() {
    int block_number = -1;
    pthread_mutex_lock(&data_bitmap_mutex);

    for(int i = 0; i < NUM_DBLOCKS; i++) {
        if(data_bitmap[i] == 0) {
            block_number = i;
            data_bitmap[i] = 1;
            break;
        }
    }

    pthread_mutex_unlock(&data_bitmap_mutex);
    return block_number;
}

void free_data_block(int block_number){
    pthread_mutex_lock(&data_bitmap_mutex);
    data_bitmap[block_number] = 0;
    pthread_mutex_unlock(&data_bitmap_mutex);
}