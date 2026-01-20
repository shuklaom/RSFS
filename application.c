/*
    Application that tests the API
*/

#include "def.h"
#include <unistd.h>

struct thread_arg {
    int id;
    char *filename; 
    int sleep_time;
    char *str;
};

// Reader Thread
void *reader_thread(void *ptr) {
    struct thread_arg *arg = (struct thread_arg *) ptr;

    int fd = RSFS_open(arg->filename, RSFS_RDONLY);
    printf("[reader %d] open file %s with READONLY; return fd=%d.\n", arg->id, arg->filename, fd);
    if(fd < 0) {
        printf("[reader %d] fail to open the file as fd<0.\n", arg->id);
        return NULL;
    }    

    RSFS_stat();

    RSFS_fseek(fd,0);

    char buf[256];
    int ret = RSFS_read(fd, buf, 256);
    if(ret > 0) {
        printf("[reader %d] read %d bytes of string: %s\n", arg->id, ret, buf);
    } else {
        printf("[reader %d] fail to read anything.\n", arg->id);
    }

    sleep(arg->sleep_time);

    printf("[reader %d] close the file.\n", arg->id);
    ret = RSFS_close(fd);
    
    RSFS_stat();        
}

// Writer Thread
void *writer_thread(void *ptr) {
    struct thread_arg *arg = (struct thread_arg *) ptr;

    int fd = RSFS_open(arg->filename, RSFS_RDWR);
    printf("[writer %d] open file %s with RDWR; return fd=%d.\n", arg->id, arg->filename, fd);
    if(fd < 0) {
        printf("[writer %d] fail to open the file as fd<0.\n", arg->id);
        return NULL;
    }    

    RSFS_stat();

    RSFS_fseek(fd, 0);
    int ret = RSFS_write(fd,arg->str, strlen(arg->str));
    if(ret > 0) {
        printf("[writer %d] write %d bytes of string.\n", arg->id, ret);
    } else {
        printf("[write %d] fail to write anything.\n", arg->id);
    }

    ret = RSFS_fseek(fd, 0);
    char buf[256];
    ret = RSFS_read(fd, buf, 256);
    if(ret > 0) {
        printf("[writer %d] read %d bytes of string: %s\n", arg->id, ret, buf);
    } else {
        printf("[writer %d] fail to read anything.\n", arg->id);
    }

    RSFS_stat();

    sleep(arg->sleep_time);

    printf("[writer %d] close the file.\n", arg->id);
    ret = RSFS_close(fd);
}

void test_concurrency() {
    int ret = RSFS_create("alice");
    printf("[main] result of RSFS_create('alice'): %d\n", ret);

    char msg_to_write[55] = "hello 1, hello 2, hello 3, hello 4, hello 5, hello 6, ";
    struct thread_arg writer_arg[2];
    writer_arg[0].id = 0;
    writer_arg[0].filename = "alice";
    writer_arg[0].sleep_time = 0;
    writer_arg[0].str = msg_to_write;
    writer_thread(&writer_arg[0]);

    pthread_t writer_threads[2];
    for(int i = 0; i < 2; i++) {
        writer_arg[i].id = i;
        writer_arg[i].filename = "alice";
        writer_arg[i].sleep_time = 2;
        writer_arg[i].str = msg_to_write;
    }

    pthread_t reader_threads[4];
    struct thread_arg reader_arg[4];
    for(int i = 0; i < 4; i++) {
        reader_arg[i].id = i;
        reader_arg[i].filename = "alice";
        reader_arg[i].sleep_time = 2;
    }

    pthread_create(&writer_threads[0], NULL, writer_thread, &writer_arg[0]);
    pthread_create(&reader_threads[0], NULL, reader_thread, &reader_arg[0]);
    pthread_create(&writer_threads[1], NULL, writer_thread, &writer_arg[1]);
    pthread_create(&reader_threads[1], NULL, reader_thread, &reader_arg[1]);
    pthread_create(&reader_threads[2], NULL, reader_thread, &reader_arg[2]);
    pthread_create(&reader_threads[3], NULL, reader_thread, &reader_arg[3]);

    for(int i = 0; i < 2; i++) {
        pthread_join(writer_threads[i], NULL);
    }
    for(int i = 0; i < 4; i++) {
        pthread_join(reader_threads[i], NULL);
    }
}

void test_isolated() {
    char str[8][16] = {"Alice", "Bob", "Charlie", "David", "Elaine", "Frank", "George", "Harry"};
    
    for(int i = 0; i < NUM_INODES; i++) {
        printf("%d\b",i);
        int ret = RSFS_create(str[i]);
        if(ret!=0){
            printf("[test_basic] fail to create file: %s.\n", str[i]);
        }
    }
    printf("[test_basic] have called to create %d files.\n", NUM_INODES);
    RSFS_stat();

    int fd[NUM_INODES];
    for(int i = 0; i < NUM_INODES; i++) {
        fd[i] = RSFS_open(str[i], RSFS_RDWR);
        if(fd[i] < 0) {
            printf("[test_basic] fail to open file: %s\n", str[i]);
        }
    }
    printf("[test_basic] have called to open %d files.\n", NUM_INODES);
    RSFS_stat();

    for(int i = 0; i < NUM_INODES; i++) {
        for(int j = 0; j <= i; j++) {
            int ret = RSFS_append(fd[i], str[i], strlen(str[i]));
        }
    }
    printf("[test_basic] have appended to each file.\n");
    RSFS_stat();

    for(int i = 0; i < NUM_INODES; i++) {
        int ret = RSFS_close(fd[i]);
        if(ret != 0) {
            printf("[test_basic] fail to close file: %s.\n", str[i]);
        }
    }
    printf("[test_basic] have closed each file.\n");
    RSFS_stat();

    for(int i = 0; i < NUM_INODES; i++) {
        fd[i] = RSFS_open(str[i], RSFS_RDONLY);
    }
    printf("[test_basic] have opened each file again.\n");
    RSFS_stat();

    for(int i = 0; i < NUM_INODES; i++) {
        char buf[NUM_POINTER * BLOCK_SIZE];
        memset(buf, 0, NUM_POINTER * BLOCK_SIZE);
        RSFS_fseek(fd[i], 0);
        RSFS_read(fd[i], buf, NUM_POINTER * BLOCK_SIZE);
        printf("File '%s' content: %s\n", str[i], buf);
        RSFS_close(fd[i]);
    }
    printf("\n[test_basic] have read and then closed each file.\n");
    RSFS_stat();

    char newText[74] = "000000111111222222333333444444555555666666777777888888999999000000111111\n";
    printf("\n[test_advanced_write] test to write 73 characters:\n %s to the file from position 3.\n", newText);
    for(int i = 0; i < NUM_INODES; i++) {
        char buf[NUM_POINTER * BLOCK_SIZE];
        memset(buf, 0, NUM_POINTER * BLOCK_SIZE);
        fd[i] = RSFS_open(str[i], RSFS_RDWR);
        RSFS_fseek(fd[i], 3);
        RSFS_write(fd[i],newText, 73);
        RSFS_fseek(fd[i], 0);
        RSFS_read(fd[i], buf, NUM_POINTER * BLOCK_SIZE);
        printf("File '%s' new content: %s\n", str[i], buf);
        RSFS_close(fd[i]);
    }
    printf("\n[test_advanced_write] have read and then closed each file.\n");
    RSFS_stat();

    printf("\n[test_advanced_cut] test to cut 36 bytes from position 9.\n");
    for(int i = 0; i < NUM_INODES; i++) {
        char buf[NUM_POINTER * BLOCK_SIZE];
        memset(buf, 0, NUM_POINTER * BLOCK_SIZE);
        fd[i] = RSFS_open(str[i], RSFS_RDWR);
        RSFS_fseek(fd[i], 9);
        RSFS_cut(fd[i], 36);
        RSFS_fseek(fd[i], 0);
        RSFS_read(fd[i], buf, NUM_POINTER * BLOCK_SIZE);
        printf("File '%s' new content: %s\n", str[i], buf);
        RSFS_close(fd[i]);
    }
    printf("\n[test_advanced_cut] have read and then closed each file.\n");
    RSFS_stat();

    for(int i = 0; i < NUM_INODES; i++) {
        RSFS_delete(str[i]);
    }
    printf("[test_basic] have deleted all files.\n");
    RSFS_stat();
}

void main(){
    int ret = RSFS_init();
    printf("[main] result of calling sys_init: %d\n", ret);
    if(ret != 0) {
        printf("[main] fail to initialize the system; run again later1\n");
        return; 
    }

    printf("\n\n-------------------Test for Isolated Cases-------------------------\n\n");
    test_isolated();

    printf("\n\n--------Test for Concurrent Readers/Writers-----------\n\n");
    test_concurrency();
}