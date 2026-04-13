#include <iostream>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

constexpr const char* SHM_NAME = "/transparent_bank";

struct Account {
    long long balance;
    long long min_balance;
    long long max_balance;
    bool frozen;
};

struct Bank {
    int size;
    Account accounts[1];
};

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <number_of_accounts>\n";
        return 1;
    }

    int N = 0;
    try {
        N = std::stoi(argv[1]);
    } catch (...) {
        std::cerr << "Err: num of accs must be integer\n";
        return 1;
    }

    if (N <= 0) {
        std::cerr << "Err: num of accs must be positive\n";
        return 1;
    }

    size_t mem_size = sizeof(Bank) + (N - 1) * sizeof(Account);

    int shm_fd = shm_open(SHM_NAME, O_CREAT | O_RDWR | O_TRUNC, 0666);
    if (shm_fd == -1) {
        perror("shm_open failed");
        return 1;
    }

    if (ftruncate(shm_fd, static_cast<off_t>(mem_size)) == -1) {
        perror("ftruncate failed");
        close(shm_fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    void* ptr = mmap(nullptr, mem_size, PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap failed");
        close(shm_fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    close(shm_fd);

    Bank* bank = static_cast<Bank*>(ptr);
    bank->size = N;

    for (int i = 0; i < N; ++i) {
        bank->accounts[i].balance     = 0;
        bank->accounts[i].min_balance = 0;
        bank->accounts[i].max_balance = 1'000'000LL;
        bank->accounts[i].frozen      = false;
    }

    std::cout << "Bank initialized successfully. " << N << " accounts created.\n";
    std::cout << "Shared memory name: " << SHM_NAME << "\n";


    return 0;
}
