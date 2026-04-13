#include <pthread.h>
#include <iostream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

constexpr const char* SHM_NAME = "/transparent_bank";

struct Account {
    long long balance;
    long long min_balance;
    long long max_balance;
    bool frozen;
};

struct Bank {
    pthread_mutex_t lock;
    int size;
    Account accounts[1];
};

int main() {
    int fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (fd == -1) {
        perror("Не удалось открыть shared memory");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("fstat не удался");
        close(fd);
        return 1;
    }

    void* ptr = mmap(nullptr, st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap не удался");
        close(fd);
        return 1;
    }

    close(fd);

    Bank* bank = static_cast<Bank*>(ptr);

    if (pthread_mutex_destroy(&bank->lock) != 0) { 
        perror("pthread_mutex_destroy не удался");
        munmap(ptr, st.st_size);
        return 1;
    }

    if (munmap(ptr, st.st_size) == -1) {
        perror("munmap не удался");
        return 1;
    }

    if (shm_unlink(SHM_NAME) == -1) { // !!!!!
        perror("shm_unlink не удался");
        return 1;
    }

    std::cout << "Банк успешно деинициализирован.\n";
    return 0;
}