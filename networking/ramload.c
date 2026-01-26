#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <string.h>
#include <sys/sysinfo.h>

typedef struct {
    size_t mb;  // megabytes to allocate
} thread_arg_t;

void* ram_stress(void* arg) {
    thread_arg_t* a = (thread_arg_t*)arg;
    size_t bytes = a->mb * 1024 * 1024;
    char* buffer = malloc(bytes);
    
    if (!buffer) {
        perror("malloc failed");
        return NULL;
    }
    
    printf("Thread allocated %zu MB, touching all pages...\n", a->mb);
    
    // Touch each page once to commit physical RAM
    size_t page = 4096;
    for (size_t i = 0; i < bytes; i += page) {
        buffer[i] = (char)(i % 256);
    }
    
    printf("Thread finished touching %zu MB, now holding memory...\n", a->mb);
    
    // Just sleep forever to hold the memory
    while (1) {
        sleep(3600);
    }
    
    // Never reached, but for cleanliness:
    free(buffer);
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <percentage> [threads]\n", argv[0]);
        fprintf(stderr, "Example: %s 23     (waste 23%% of RAM)\n", argv[0]);
        fprintf(stderr, "Example: %s 50 4   (waste 50%% using 4 threads)\n", argv[0]);
        return 1;
    }
    
    // Get total RAM
    struct sysinfo info;
    if (sysinfo(&info) != 0) {
        perror("sysinfo failed");
        return 1;
    }
    
    long total_ram_mb = info.totalram / (1024 * 1024);
    int percentage = atoi(argv[1]);
    int threads = (argc >= 3) ? atoi(argv[2]) : 1;
    
    if (percentage < 1 || percentage > 100) {
        fprintf(stderr, "Error: percentage must be between 1 and 100\n");
        return 1;
    }
    
    if (threads < 1) {
        fprintf(stderr, "Error: threads must be at least 1\n");
        return 1;
    }
    
    int mb_to_allocate = (total_ram_mb * percentage) / 100;
    
    printf("===========================================\n");
    printf("Total RAM detected: %ld MB\n", total_ram_mb);
    printf("Percentage to waste: %d%%\n", percentage);
    printf("RAM to allocate: %d MB\n", mb_to_allocate);
    printf("Using threads: %d\n", threads);
    printf("===========================================\n");
    
    pthread_t tid[threads];
    thread_arg_t arg = { .mb = mb_to_allocate / threads };
    
    printf("\nStarting allocation...\n");
    
    for (int i = 0; i < threads; i++) {
        if (pthread_create(&tid[i], NULL, ram_stress, &arg) != 0) {
            perror("pthread_create failed");
            return 1;
        }
    }
    
    printf("\nAll threads started. Press Ctrl+C to stop.\n");
    printf("Check RAM usage with: adb shell dumpsys meminfo\n\n");
    
    for (int i = 0; i < threads; i++) {
        pthread_join(tid[i], NULL);
    }
    
    return 0;
}