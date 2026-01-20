/*
    implementation of API
*/

#include "def.h"

pthread_mutex_t mutex_for_fs_stat;


// Initialize file system - should be called as the first thing before accessing this file system

int RSFS_init() {
    for(int i = 0; i < NUM_DBLOCKS; i++) {
        void *block = malloc(BLOCK_SIZE);
        
        if(block == NULL) {
            printf("[init] fails to init data_blocks\n");
            return -1;
        }

        data_blocks[i] = block;  
    } 

    for(int i = 0; i < NUM_DBLOCKS; i++) {
        data_bitmap[i] = 0;
    }

    pthread_mutex_init(&data_bitmap_mutex, NULL);
    
    for(int i = 0; i < NUM_INODES; i++) {
        inode_bitmap[i] = 0;
    }

    pthread_mutex_init(&inode_bitmap_mutex, NULL);    

    for(int i = 0; i < NUM_INODES; i++) {
        inodes[i].length = 0;

        for(int j = 0; j < NUM_POINTER; j++) {
            inodes[i].block[j] = -1;
        }
        
        inodes[i].num_current_reader = 0;
        pthread_mutex_init(&inodes[i].rw_mutex, NULL);
        pthread_mutex_init(&inodes[i].read_mutex, NULL);
    }

    pthread_mutex_init(&inodes_mutex, NULL); 

    for(int i = 0; i < NUM_OPEN_FILE; i++) {
        struct open_file_entry entry = open_file_table[i];
        entry.used = 0;
        pthread_mutex_init(&entry.entry_mutex, NULL);
        entry.position = 0;
        entry.access_flag = -1;
    }

    pthread_mutex_init(&open_file_table_mutex, NULL); 
    root_dir.head = root_dir.tail = NULL;
    pthread_mutex_init(&mutex_for_fs_stat, NULL);

    return 0;
}

/* 
    Create file if: 
        1) file does not exist, create the file and return 0.
        2) file_name already exists, return -1.
        otherwise, return -2.
*/
int RSFS_create(char *file_name) {
    struct dir_entry *dir_entry = search_dir(file_name);

    if(dir_entry) {
        printf("[create] file (%s) already exists.\n", file_name);
        return -1;
    } else {
        if(DEBUG) printf("[create] file (%s) does not exist.\n", file_name);

        dir_entry = insert_dir(file_name);
        if(DEBUG) printf("[create] insert a dir_entry with file_name:%s.\n", dir_entry->name);
        
        int inode_number = allocate_inode();
        if(inode_number < 0) {
            printf("[create] fail to allocate an inode.\n");
            return -2;
        }
        if(DEBUG) printf("[create] allocate inode with number:%d.\n", inode_number);
        dir_entry->inode_number = inode_number;
        
        return 0;
    }
}

/*
    Open a file with RSFS_RDONLY or RSFS_RDWR flags when flag equals: 
        1) RSFS_RDONLY:
            - if the file is currently opened with RSFS_RDWR -> the caller should be blocked; 
            otherwise, the file is opened and the descriptor is returned
        2) RSFS_RDWR:
            - if the file is currently opened with RSFS_RDWR or RSFS_RDONLY -> the caller should be blocked;
            otherwise, the file is opened and the desrcriptor is returned
*/
int RSFS_open(char *file_name, int access_flag) {
    if(access_flag != RSFS_RDONLY && access_flag != RSFS_RDWR)
        return -1;
    struct dir_entry *dir_entry = search_dir(file_name);

    struct inode *inode = &inodes[dir_entry->inode_number];
    
    if(access_flag == RSFS_RDONLY) {
        pthread_mutex_lock(&inode->read_mutex);
        inode->num_current_reader++;
        if(inode->num_current_reader == 1) {
            pthread_mutex_lock(&inode->rw_mutex);
        }
        pthread_mutex_unlock(&inode->read_mutex);
    } else {
        pthread_mutex_lock(&inode->rw_mutex);
    }

    int fd = allocate_open_file_entry(access_flag, dir_entry);

    return fd;
}

// Append the content in buffer to the end of the file of descriptor fd

int RSFS_append(int fd, void *buf, int size) {
    if((fd < 0 || fd >= NUM_OPEN_FILE) || size <= 0)
        return -1;

    struct open_file_entry *open_file_entry = &open_file_table[fd];

    if(open_file_entry->access_flag != RSFS_RDWR)
        return -1;

    int position = open_file_entry->position;

    struct dir_entry *dir_entry = open_file_entry->dir_entry;

    struct inode *inode = &inodes[dir_entry->inode_number];

    position = inode->length;

    int appendSize = 0;

    while(appendSize < size) {
        if(position % BLOCK_SIZE == 0) {
            int success = inode->block[position / BLOCK_SIZE] = allocate_data_block();

            if(success == -1) {
                break;
            }
        }
        
        int memmoveSize = size - appendSize;
        int dataBlockSpace = BLOCK_SIZE - (position % BLOCK_SIZE);

        if(memmoveSize > dataBlockSpace) {
            memmoveSize = dataBlockSpace;
        }

        memmove(data_blocks[inode->block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), buf + appendSize, memmoveSize);

        position += memmoveSize;
        appendSize += memmoveSize;
    }
     
    pthread_mutex_lock(&open_file_entry->entry_mutex);
    open_file_entry->position = position;
    pthread_mutex_unlock(&open_file_entry->entry_mutex);

    pthread_mutex_lock(&inodes_mutex);
    inode->length += appendSize;
    pthread_mutex_unlock(&inodes_mutex);
    
    return appendSize;
}

// Update current position of the file (which is in the open_file_entry) to offset

int RSFS_fseek(int fd, int offset) {
    if(fd < 0 || fd >= NUM_OPEN_FILE)
        return -1;

    struct open_file_entry *open_file_entry = &open_file_table[fd];

    int position = open_file_entry->position;

    struct dir_entry *dir_entry = open_file_entry->dir_entry;

    struct inode inode = inodes[dir_entry->inode_number];
    int length = inode.length;

    if(offset < 0 && offset > length)
        return position;
    position = offset;
    pthread_mutex_lock(&open_file_entry->entry_mutex);
    open_file_entry->position = position;
    pthread_mutex_unlock(&open_file_entry->entry_mutex);

    return position;
}

// Read from file from the current position for up to size bytes

int RSFS_read(int fd, void *buf, int size) {   
    if((fd < 0 || fd >= NUM_OPEN_FILE) || size <= 0)
        return -1;

    struct open_file_entry *open_file_entry = &open_file_table[fd];

    int position = open_file_entry->position;

    struct dir_entry *dir_entry = open_file_entry->dir_entry;

    struct inode inode = inodes[dir_entry->inode_number];

    int actualBytesRead = 0;

    while(actualBytesRead < size) {
        if(position == inode.length) {
            break;
        }

        int memmoveSize = BLOCK_SIZE - (position % BLOCK_SIZE);

        if(memmoveSize > (size - actualBytesRead)) {
            memmoveSize = size - actualBytesRead;
        } else if(memmoveSize > (inode.length - position)) {
            memmoveSize = inode.length - position;
        }

        memmove(buf + actualBytesRead, data_blocks[inode.block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), memmoveSize);

        position += memmoveSize;
        actualBytesRead += memmoveSize;
    }

    pthread_mutex_lock(&open_file_entry->entry_mutex);
    open_file_entry->position = position;
    pthread_mutex_unlock(&open_file_entry->entry_mutex);

    return actualBytesRead;
}

// Close file - return 0 if succeed                                                                                                        DONE

int RSFS_close(int fd) {
    if(fd < 0 || fd >= NUM_OPEN_FILE)
        return -1;

    struct open_file_entry open_file_entry = open_file_table[fd];

    struct dir_entry *dir_entry = open_file_entry.dir_entry;

    struct inode *inode = &inodes[dir_entry->inode_number];

    if(open_file_entry.access_flag == RSFS_RDONLY) {
        pthread_mutex_lock(&inode->read_mutex);
        inode->num_current_reader--;
        if(inode->num_current_reader == 0) {
            pthread_mutex_unlock(&inode->rw_mutex);
        }
        pthread_mutex_unlock(&inode->read_mutex);
    } else {
        pthread_mutex_unlock(&inode->rw_mutex);
    }

    free_open_file_entry(fd);

    return 0;
}

// Delete file                                                                                                                             DONE

int RSFS_delete(char *file_name) {
    struct dir_entry *dir_entry = search_dir(file_name);

    struct inode *inode = &inodes[dir_entry->inode_number];

    for(int i = 0; inode->block[i] != -1; i++) {
        free_data_block(inode->block[i]);
    }

    free_inode(dir_entry->inode_number);

    delete_dir(file_name);

    return 0;
}

// Print status of the file system

void RSFS_stat() {
    pthread_mutex_lock(&mutex_for_fs_stat);

    printf("\nCurrent status of the file system:\n\n %16s%10s%10s\n", "File Name", "Length", "iNode #");

    struct dir_entry *dir_entry = root_dir.head;
    while(dir_entry != NULL) {
        int inode_number = dir_entry->inode_number;
        struct inode *inode = &inodes[inode_number];
        
        printf("%16s%10d%10d\n", dir_entry->name, inode->length, inode_number);
        dir_entry = dir_entry->next;
    }
    
    int db_used = 0;
    for(int i = 0; i < NUM_DBLOCKS; i++) db_used += data_bitmap[i];
    printf("\nTotal Data Blocks: %4d,  Used: %d,  Unused: %d\n", NUM_DBLOCKS, db_used, NUM_DBLOCKS - db_used);

    int inodes_used = 0;
    for(int i = 0; i < NUM_INODES; i++) inodes_used += inode_bitmap[i];
    printf("Total iNode Blocks: %3d,  Used: %d,  Unused: %d\n", NUM_INODES, inodes_used, NUM_INODES - inodes_used);

    int of_num = 0;
    for(int i = 0; i < NUM_OPEN_FILE; i++) of_num += open_file_table[i].used;
    printf("Total Opened Files: %3d\n\n", of_num);

    pthread_mutex_unlock(&mutex_for_fs_stat);
}

// Write the content of size (bytes) in buf to the file (of descripter fd) from current position for up to size bytes

int RSFS_write(int fd, void *buf, int size) {   
    if((fd < 0 || fd >= NUM_OPEN_FILE) || size <= 0)
        return -1;
    struct open_file_entry *open_file_entry = &open_file_table[fd];

    int position = open_file_entry->position;

    struct dir_entry *dir_entry = open_file_entry->dir_entry;

    struct inode *inode = &inodes[dir_entry->inode_number];

    int writeSize = 0;
    while(writeSize < size) {
        if(position % BLOCK_SIZE == 0 && inode->block[position / BLOCK_SIZE] == -1) {
            int success = inode->block[position / BLOCK_SIZE] = allocate_data_block();

            if(success == -1) {
                break;
            }
        }
        
        int memmoveSize = size - writeSize;
        int dataBlockSpace = BLOCK_SIZE - (position % BLOCK_SIZE);

        if(memmoveSize > dataBlockSpace) {
            memmoveSize = dataBlockSpace;
        }

        memmove(data_blocks[inode->block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), buf + writeSize, memmoveSize);

        position += memmoveSize;
        writeSize += memmoveSize;
    }

    int newLength = position;

    while(position < inode->length) {
        if(position % BLOCK_SIZE == 0) {
            free_data_block(inode->block[position / BLOCK_SIZE]);
        }

        memmove(data_blocks[inode->block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), "\0", 1);

        position++;
    }
     
    pthread_mutex_lock(&open_file_entry->entry_mutex);
    open_file_entry->position = newLength;
    pthread_mutex_unlock(&open_file_entry->entry_mutex);

    pthread_mutex_lock(&inodes_mutex);
    inode->length = newLength;
    pthread_mutex_unlock(&inodes_mutex);

    return writeSize;
}

// Cut the content from the current position for up to size (bytes) from the file of descriptor fd

int RSFS_cut(int fd, int size) { 
    if((fd < 0 || fd >= NUM_OPEN_FILE) || size <= 0)
        return -1;

    struct open_file_entry *open_file_entry = &open_file_table[fd];

    int position = open_file_entry->position;

    struct dir_entry *dir_entry = open_file_entry->dir_entry;

    struct inode *inode = &inodes[dir_entry->inode_number];
    int inodeLength = inode->length;

    int cutSize = size;
    
    if(cutSize > (inodeLength - position)) {
        cutSize = (inodeLength - position);
    }

    while(position < (inodeLength - cutSize)) {
        int memmoveSize = inodeLength - (position + cutSize);
        
        if(memmoveSize > (BLOCK_SIZE - (position % BLOCK_SIZE))) {
            memmoveSize = BLOCK_SIZE - (position % BLOCK_SIZE);
        }

        if(memmoveSize > (BLOCK_SIZE - ((position + cutSize) % BLOCK_SIZE))) {
            memmoveSize = BLOCK_SIZE - ((position + cutSize) % BLOCK_SIZE);
        }

        memmove(data_blocks[inode->block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), data_blocks[inode->block[(position + cutSize) / BLOCK_SIZE]] + ((position + cutSize) % BLOCK_SIZE), memmoveSize);

        position += memmoveSize;
    }

    while(position < inode->length) {
        if(position % BLOCK_SIZE == 0) {
            free_data_block(inode->block[position / BLOCK_SIZE]);
        }
        memmove(data_blocks[inode->block[position / BLOCK_SIZE]] + (position % BLOCK_SIZE), "\0", 1);
        position++;
    }

    int newLength = inodeLength - cutSize;

    pthread_mutex_lock(&inodes_mutex);
    inode->length = newLength;
    pthread_mutex_unlock(&inodes_mutex);

    return cutSize;
}