#include <pthread.h>
#include <iostream>
#include <string>
#include <sstream>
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
    pthread_mutex_t lock;
    int size;
    Account accounts[1];
};

void print_help() {
    std::cout << "\n========== Доступные команды ==========\n";
    std::cout << "get balance <A>        - показать текущий баланс счета A\n";
    std::cout << "get min <A>            - показать минимальный лимит счета A\n";
    std::cout << "get max <A>            - показать максимальный лимит счета A\n";
    std::cout << "get frozen <A>         - показать, заморожен ли счет A\n";
    std::cout << "freeze <A>             - заморозить счет A\n";
    std::cout << "unfreeze <A>           - разморозить счет A\n";
    std::cout << "transfer <A> <B> <X>   - перевести X со счета A на счет B\n";
    std::cout << "add_all <X>            - зачислить X на все счета\n";
    std::cout << "sub_all <X>            - списать X со всех счетов\n";
    std::cout << "set min <A> <X>        - установить минимальный лимит X для счета A\n";
    std::cout << "set max <A> <X>        - установить максимальный лимит X для счета A\n";
    std::cout << "help                   - показать это сообщение\n";
    std::cout << "exit                   - выйти\n";
    std::cout << "=======================================\n\n";
}

bool valid_account(Bank* bank, int acc) {
    return acc >= 0 && acc < bank->size;
}

int main() {
    std::cout << "Клиент банка запущен...\n";

    int fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (fd == -1) {
        perror("Не удалось подключиться к банку");
        std::cout << "Сначала нужно запустить инициализатор ./shm_init N\n";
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

    std::cout << "Подключились! Счетов в банке: " << bank->size << "\n";
    print_help();

    std::string line;

    while (std::getline(std::cin, line)) {
        if (line.empty()) {
            continue;
        }

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "exit") {
            break;
        }

        if (cmd == "help") {
            print_help();
            continue;
        }

        if (cmd == "get") {
            std::string type;
            int acc;

            if (!(iss >> type >> acc)) {
                std::cout << "Ошибка: неверный формат команды get\n";
                continue;
            }

            if (!valid_account(bank, acc)) {
                std::cout << "Ошибка: неверный номер счета\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            if (type == "balance") {
                std::cout << "Баланс счета " << acc << ": "
                          << bank->accounts[acc].balance << "\n";
            } else if (type == "min") {
                std::cout << "Мин. лимит счета " << acc << ": "
                          << bank->accounts[acc].min_balance << "\n";
            } else if (type == "max") {
                std::cout << "Макс. лимит счета " << acc << ": "
                          << bank->accounts[acc].max_balance << "\n";
            } else if (type == "frozen") {
                std::cout << "Счет " << acc << " "
                          << (bank->accounts[acc].frozen ? "заморожен" : "не заморожен")
                          << "\n";
            } else {
                std::cout << "Ошибка: неизвестный параметр для get\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "freeze") {
            int acc;

            if (!(iss >> acc)) {
                std::cout << "Ошибка: неверный формат команды freeze\n";
                continue;
            }

            if (!valid_account(bank, acc)) {
                std::cout << "Ошибка: неверный номер счета\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            if (bank->accounts[acc].frozen) {
                std::cout << "Ошибка: счет уже заморожен\n";
            } else {
                bank->accounts[acc].frozen = true;
                std::cout << "Успех: счет " << acc << " заморожен\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "unfreeze") {
            int acc;

            if (!(iss >> acc)) {
                std::cout << "Ошибка: неверный формат команды unfreeze\n";
                continue;
            }

            if (!valid_account(bank, acc)) {
                std::cout << "Ошибка: неверный номер счета\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            if (!bank->accounts[acc].frozen) {
                std::cout << "Ошибка: счет и так не заморожен\n";
            } else {
                bank->accounts[acc].frozen = false;
                std::cout << "Успех: счет " << acc << " разморожен\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "transfer") {
            int from, to;
            long long amount;

            if (!(iss >> from >> to >> amount)) {
                std::cout << "Ошибка: неверный формат команды transfer\n";
                continue;
            }

            if (!valid_account(bank, from) || !valid_account(bank, to)) {
                std::cout << "Ошибка: неверный номер счета\n";
                continue;
            }

            if (amount <= 0) {
                std::cout << "Ошибка: сумма перевода должна быть положительной\n";
                continue;
            }

            if (from == to) {
                std::cout << "Ошибка: нельзя переводить на тот же самый счет\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            Account& acc_from = bank->accounts[from];
            Account& acc_to = bank->accounts[to];

            if (acc_from.frozen || acc_to.frozen) {
                std::cout << "Ошибка: один из счетов заморожен\n";
            } else if (acc_from.balance - amount < acc_from.min_balance) {
                std::cout << "Ошибка: перевод нарушает минимальный лимит счета " << from << "\n";
            } else if (acc_to.balance + amount > acc_to.max_balance) {
                std::cout << "Ошибка: перевод нарушает максимальный лимит счета " << to << "\n";
            } else {
                acc_from.balance -= amount;
                acc_to.balance += amount;
                std::cout << "Успех: переведено " << amount
                          << " со счета " << from
                          << " на счет " << to << "\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "add_all") {
            long long amount;

            if (!(iss >> amount)) {
                std::cout << "Ошибка: неверный формат команды add_all\n";
                continue;
            }

            if (amount <= 0) {
                std::cout << "Ошибка: сумма должна быть положительной\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            bool ok = true;
            for (int i = 0; i < bank->size; ++i) {
                if (bank->accounts[i].frozen) {
                    std::cout << "Ошибка: счет " << i << " заморожен\n";
                    ok = false;
                    break;
                }
                if (bank->accounts[i].balance + amount > bank->accounts[i].max_balance) {
                    std::cout << "Ошибка: операция нарушает максимальный лимит счета " << i << "\n";
                    ok = false;
                    break;
                }
            }

            if (ok) {
                for (int i = 0; i < bank->size; ++i) {
                    bank->accounts[i].balance += amount;
                }
                std::cout << "Успех: на все счета зачислено по " << amount << "\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "sub_all") {
            long long amount;

            if (!(iss >> amount)) {
                std::cout << "Ошибка: неверный формат команды sub_all\n";
                continue;
            }

            if (amount <= 0) {
                std::cout << "Ошибка: сумма должна быть положительной\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            bool ok = true;
            for (int i = 0; i < bank->size; ++i) {
                if (bank->accounts[i].frozen) {
                    std::cout << "Ошибка: счет " << i << " заморожен\n";
                    ok = false;
                    break;
                }
                if (bank->accounts[i].balance - amount < bank->accounts[i].min_balance) {
                    std::cout << "Ошибка: операция нарушает минимальный лимит счета " << i << "\n";
                    ok = false;
                    break;
                }
            }

            if (ok) {
                for (int i = 0; i < bank->size; ++i) {
                    bank->accounts[i].balance -= amount;
                }
                std::cout << "Успех: со всех счетов списано по " << amount << "\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else if (cmd == "set") {
            std::string type;
            int acc;
            long long value;

            if (!(iss >> type >> acc >> value)) {
                std::cout << "Ошибка: неверный формат команды set\n";
                continue;
            }

            if (!valid_account(bank, acc)) {
                std::cout << "Ошибка: неверный номер счета\n";
                continue;
            }

            pthread_mutex_lock(&bank->lock);

            Account& account = bank->accounts[acc];

            if (type == "min") {
                if (value > account.max_balance) {
                    std::cout << "Ошибка: min не может быть больше max\n";
                } else if (value > account.balance) {
                    std::cout << "Ошибка: текущий баланс меньше нового минимального лимита\n";
                } else {
                    account.min_balance = value;
                    std::cout << "Успех: для счета " << acc
                              << " установлен min = " << value << "\n";
                }
            } else if (type == "max") {
                if (value < account.min_balance) {
                    std::cout << "Ошибка: max не может быть меньше min\n";
                } else if (value < account.balance) {
                    std::cout << "Ошибка: текущий баланс больше нового максимального лимита\n";
                } else {
                    account.max_balance = value;
                    std::cout << "Успех: для счета " << acc
                              << " установлен max = " << value << "\n";
                }
            } else {
                std::cout << "Ошибка: можно использовать только set min или set max\n";
            }

            pthread_mutex_unlock(&bank->lock);
        }

        else {
            std::cout << "Ошибка: неизвестная команда\n";
            print_help();
        }
    }

    munmap(ptr, st.st_size);
    return 0;
}
