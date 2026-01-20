/*
    Allocation of inodes, inode bitmap, and mutexes to guard them;
    routines for inode management.
*/

#include "def.h"

// Allocation of inodes, inode bitmap and mutexes
struct inode inodes[NUM_INODES];
pthread_mutex_t inodes_mutex;
int inode_bitmap[NUM_INODES];
pthread_mutex_t inode_bitmap_mutex;

/*
    To allocate an empty inode and return the inode-number;
    if no free inode is available, return -1.
*/
int allocate_inode() {
    int inode_number = -1;

    pthread_mutex_lock(&inode_bitmap_mutex);

    for(int i = 0; i < NUM_INODES; i++) {
        if(inode_bitmap[i] == 0) {
            inode_number = i;
            inode_bitmap[i] = 1;
            inodes[i].length = 0;
            for(int j = 0; j < NUM_POINTER; j++) inodes[i].block[j] = -1;
            inodes[i].num_current_reader = 0;
            pthread_mutex_init(&inodes[i].read_mutex, NULL);
            pthread_mutex_init(&inodes[i].rw_mutex, NULL);

            break;
        }
    }

    pthread_mutex_unlock(&inode_bitmap_mutex);

    return inode_number;
}

// To free an inode with provided inode_number
void free_inode(int inode_number){
    pthread_mutex_lock(&inode_bitmap_mutex);
    inode_bitmap[inode_number] = 0;
    pthread_mutex_unlock(&inode_bitmap_mutex);
}