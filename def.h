/*
    Definitions of constants, data structures, and API
*/

#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdio.h>

// global constants
#define NUM_INODES 8
#define NUM_DBLOCKS 32
#define NUM_POINTER 8
#define BLOCK_SIZE 32
#define NUM_OPEN_FILE 8

#define RSFS_RDONLY 0
#define RSFS_RDWR 1

#define RSFS_SEEK_SET 0
#define RSFS_SEEK_CUR 1
#define RSFS_SEEK_END 2

#define DEBUG 0

struct dir_entry {
    char *name;
    int inode_number;
    struct dir_entry *next;
    struct dir_entry *prev;
};

struct root_dir {
    struct dir_entry *head;
    struct dir_entry *tail;
    pthread_mutex_t mutex;
};
extern struct root_dir root_dir;

struct inode {
    int block[NUM_POINTER];
    int length;
    int num_current_reader;
    pthread_mutex_t rw_mutex;
    pthread_mutex_t read_mutex;
};
extern struct inode inodes[NUM_INODES];
extern pthread_mutex_t inodes_mutex;
extern int inode_bitmap[NUM_INODES];
extern pthread_mutex_t inode_bitmap_mutex;
extern int data_bitmap[NUM_DBLOCKS];
extern pthread_mutex_t data_bitmap_mutex;
extern void *data_blocks[BLOCK_SIZE];
struct open_file_entry {
    int used;
    pthread_mutex_t entry_mutex;
    struct dir_entry *dir_entry;
    int position;
    int access_flag;
};
extern struct open_file_entry open_file_table[NUM_OPEN_FILE];
extern pthread_mutex_t open_file_table_mutex;
struct dir_entry *search_dir(char *file_name);
struct dir_entry *insert_dir(char *file_name);
int delete_dir(char *file_name);
int allocate_inode();
void free_inode(int inode_number);
int allocate_data_block();
void free_data_block(int block_number);
int allocate_open_file_entry(int access_flag, struct dir_entry *dir_entry);
void free_open_file_entry(int fd);
int RSFS_init();
void RSFS_stat();
int RSFS_create(char *file_name);
int RSFS_open(char *file_name, int access_flag);
int RSFS_append(int fd, void *buf, int size);
int RSFS_fseek(int fd, int offset);
int RSFS_read(int fd, void *buf, int size);
int RSFS_close(int fd);
int RSFS_write(int fd, void *buf, int size);
int RSFS_cut(int fd, int size); 
int RSFS_delete(char *file_name);