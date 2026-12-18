#include <iostream>
#include <fstream>
#include <windows.h>
#include <string>

#define USE_MUTEX 1

struct BankAccount {
    int accountNumber;
    int balance;
};

const std::string MUTEX_NAME = "Local\\%Moskvina%Mutex";
const std::string ACCOUNT_FILE = "account.bin";
const std::string LOG_FILE = "operations.log";

HANDLE hMutex;

bool SaveAccount(const BankAccount& account) {
    std::ofstream file(ACCOUNT_FILE, std::ios::binary);
    if (!file.is_open()) return false;
    file.write(reinterpret_cast<const char*>(&account), sizeof(BankAccount));
    file.close();
    return true;
}

bool LoadAccount(BankAccount& account) {
    std::ifstream file(ACCOUNT_FILE, std::ios::binary);
    if (!file.is_open()) {
        account.accountNumber = 1110001;
        account.balance = 10000;
        SaveAccount(account);
        return true;
    }
    file.read(reinterpret_cast<char*>(&account), sizeof(BankAccount));
    file.close();
    return true;
}

bool CatchMutex() {
#if !USE_MUTEX
    return true;
#else
    DWORD result = WaitForSingleObject(hMutex, 3000);
    if (result == WAIT_OBJECT_0) {
        return true;
    }
    if (result == WAIT_ABANDONED) {
        std::cout << "PID " << GetCurrentProcessId() << ". Мьютекс покинут владельцем. Проверка данных...\n";
        BankAccount account;
        if (LoadAccount(account)) {
            if (account.balance < 0 || account.balance > INT_MAX) {
                account.balance = 10000;
                std::cout << "PID " << GetCurrentProcessId() << ". Баланс поврежден, восстановлен до 10000.\n";
                SaveAccount(account);
            }
            if (account.accountNumber <= 0) {
                account.accountNumber = 1110001;
                std::cout << "PID " << GetCurrentProcessId() << ". Номер счета поврежден, восстановлен до 1110001.\n";
                SaveAccount(account);
            }
        }
        return true;
    }
    if (result == WAIT_TIMEOUT) {
        std::cout << "PID " << GetCurrentProcessId() << ". Превышено время ожидания (3000 мс). Операция отменена.\n";
        return false;
    }
    return false;
#endif
}

void ReleaseMutexAll() {
#if USE_MUTEX
    if (hMutex != NULL) {
        ReleaseMutex(hMutex);
    }
#endif
}

void ShowBalance() {
    if (!CatchMutex()) return;

    BankAccount account;
    if (LoadAccount(account)) {
        std::cout << "Номер счета: " << account.accountNumber << "\n";
        std::cout << "Текущий баланс: " << account.balance << " руб.\n";
    }
    else {
        std::cout << "Ошибка чтения счета.\n";
    }

    ReleaseMutexAll();
}

bool Deposit(int money) {
    if (money <= 0) {
        std::cout << "Сумма должна быть положительной.\n";
        return false;
    }

    if (!CatchMutex()) return false;

    BankAccount account;
    if (!LoadAccount(account)) {
        ReleaseMutexAll();
        return false;
    }

#if !USE_MUTEX
    Sleep(200);
#endif

    if (account.balance > INT_MAX - money) {
        std::cout << "Ошибка: превышен максимальный размер баланса.\n";
        ReleaseMutexAll();
        return false;
    }

    account.balance += money;
    bool success = SaveAccount(account);
    ReleaseMutexAll();

    if (success) {
        std::cout << "Успешное пополнение на " << money << " руб. Новый баланс: " << account.balance << " руб.\n";
    }
    return success;
}

bool Withdraw(int money) {
    if (money <= 0) {
        std::cout << "Сумма должна быть положительной.\n";
        return false;
    }

    if (!CatchMutex()) return false;

    BankAccount account;
    if (!LoadAccount(account)) {
        ReleaseMutexAll();
        return false;
    }

#if !USE_MUTEX
    Sleep(200);
#endif

    if (account.balance < money) {
        std::cout << "Недостаточно средств на счете.\n";
        ReleaseMutexAll();
        return false;
    }

    account.balance -= money;
    bool success = SaveAccount(account);
    ReleaseMutexAll();

    if (success) {
        std::cout << "Успешное снятие " << money << " руб. Новый баланс: " << account.balance << " руб.\n";
    }
    return success;
}

void LogOperation(int pid, int startBalance, const std::string& type, int amount, int endBalance, bool status) {
    std::ofstream logFile(LOG_FILE, std::ios::app);
    if (logFile.is_open()) {
        logFile << pid << " | "
            << startBalance << " | "
            << type << " | "
            << amount << " | "
            << endBalance << " | "
            << (status ? "Успех" : "Отмена") << "\n";
        logFile.close();
    }
}

void AutoOperations() {
    std::cout << "Запуск 20 случайных операций...\n";
    std::srand(static_cast<unsigned int>(std::time(NULL)) + GetCurrentProcessId());

    for (int i = 0; i < 20; ++i) {
        if (!CatchMutex()) {
            Sleep(100);
            continue;
        }

        BankAccount account;
        if (!LoadAccount(account)) {
            ReleaseMutexAll();
            continue;
        }

#if !USE_MUTEX
        Sleep(200);
#endif

        int startBalance = account.balance;
        bool isDeposit = (std::rand() % 2) == 0;
        int money = 100 + (std::rand() % 901);
        std::string type = isDeposit ? "Пополнение" : "Снятие";
        bool status = false;
        int endBalance = startBalance;

        if (isDeposit) {
            if (account.balance <= INT_MAX - money) {
                account.balance += money;
                status = true;
            }
        }
        else {
            if (account.balance >= money) {
                account.balance -= money;
                status = true;
            }
        }

        endBalance = account.balance;
        SaveAccount(account);
        ReleaseMutexAll();

        std::cout << "PID " << GetCurrentProcessId() << "| "
            << type << ": " << money << " руб. | "
            << "Баланс: " << startBalance << " -> " << endBalance
            << " | Статус: " << (status ? "Успех" : "Отмена") << "\n";

        LogOperation(GetCurrentProcessId(), startBalance, type, money, endBalance, status);

        Sleep(100 + (std::rand() % 401));
    }
    std::cout << "Автоматические операции завершены.\n";
}

int main() {
    std::setlocale(LC_ALL, "Russian");

    hMutex = CreateMutexA(NULL, FALSE, MUTEX_NAME.c_str());
    if (hMutex == NULL) {
        std::cerr << "Ошибка создания мьютекса!\n";
        return 1;
    }

    while (true) {
        std::cout << "\nБАНКОВСКИЙ ТЕРМИНАЛ\n";
        std::cout << "1. Просмотреть баланс\n";
        std::cout << "2. Пополнить счет\n";
        std::cout << "3. Снять средства\n";
        std::cout << "4. Автоматически выполнить 20 случайных операций\n";
        std::cout << "5. Выход\n";

        int choice;
        if (!(std::cin >> choice)) {
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            std::cout << "Некорректный ввод.\n";
            continue;
        }

        switch (choice) {
        case 1:
            ShowBalance();
            break;
        case 2: {
            int amount;
            std::cout << "Введите сумму пополнения: ";
            std::cin >> amount;
            Deposit(amount);
            break;
        }
        case 3: {
            int amount;
            std::cout << "Введите сумму снятия: ";
            std::cin >> amount;
            Withdraw(amount);
            break;
        }
        case 4:
            AutoOperations();
            break;
        case 5:
            std::cout << "Завершение работы...\n";
            ReleaseMutexAll();
            CloseHandle(hMutex);
            return 0;
        default:
            std::cout << "Неверный выбор. Попробуйте снова.\n";
        }
    }

    return 0;
}