/*
    Allocation of global variable root_dir;
    routines for directory management
*/

#include "def.h"

struct root_dir root_dir;

struct dir_entry *search_dir_internal(char *file_name) {
    struct dir_entry *dir_entry = root_dir.head;
    
    while(dir_entry) {
        if(strcmp(dir_entry->name, file_name) == 0) {
            break;
        } 
        dir_entry = dir_entry->next;
    }
    
    return dir_entry;
}

struct dir_entry *search_dir(char *file_name) {    
    pthread_mutex_lock(&root_dir.mutex);

    struct dir_entry *dir_entry = search_dir_internal(file_name);
    
    pthread_mutex_unlock(&root_dir.mutex);

    return dir_entry;
}

/*
    Insert an entry with provided file_name and return it;
    if such entry exists already, return it directly.
*/
struct dir_entry *insert_dir(char *file_name) {
    pthread_mutex_lock(&root_dir.mutex);

    struct dir_entry *dir_entry = search_dir_internal(file_name);
    
    if(!dir_entry) {
        dir_entry = (struct dir_entry *) malloc(sizeof(struct dir_entry));
        if(dir_entry == NULL) {
            printf("[insert_dir] fail to allocate a space for dir_entry.\n");
            pthread_mutex_unlock(&root_dir.mutex);
            return NULL;
        }

        dir_entry->name = file_name;
        dir_entry->inode_number = -1;
        dir_entry->next = dir_entry->prev = NULL;

        if(root_dir.tail) {
            root_dir.tail->next = dir_entry;
            dir_entry->prev = root_dir.tail;
            root_dir.tail = dir_entry;
        } else {
            root_dir.head = root_dir.tail = dir_entry;
        }
    } 

    pthread_mutex_unlock(&root_dir.mutex);

    return dir_entry;
}

/*
    Delete the entry matching provided file_name if it exists;
    return 0 for success or -1 for an error
*/
int delete_dir(char *file_name) {
    pthread_mutex_lock(&root_dir.mutex);

    int ret = -1;

    struct dir_entry *dir_entry = search_dir_internal(file_name); 

    if(dir_entry) {
        if(dir_entry->prev) {
            dir_entry->prev->next = dir_entry->next;
            if(dir_entry->next) {
                dir_entry->next->prev = dir_entry->prev;
            } else {
                root_dir.tail = dir_entry->prev;
            } 
        } else {
            root_dir.head = dir_entry->next;
            if(dir_entry->next) {
                dir_entry->next->prev=NULL;
            } else {
                root_dir.tail = NULL;
            }
        }
        
        ret = 0;
    }

    pthread_mutex_unlock(&root_dir.mutex);

    return ret;
}