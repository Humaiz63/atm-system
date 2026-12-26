#include <cassert>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

struct Transaction {
    string timestamp;
    string type;
    double amount;
    string note;
};

struct Account {
    int accountNumber;
    string holderName;
    int pin;
    double balance;
    double dailyWithdrawn;
    string lastWithdrawDate;
    vector<Transaction> history;
};

const double DAILY_WITHDRAW_LIMIT = 50000.0;
const string DATA_FILE = "atm_data.txt";

string currentDate() {
    time_t now = time(nullptr);
    tm *lt = localtime(&now);
    char buf[16];
    strftime(buf, sizeof(buf), "%Y-%m-%d", lt);
    return string(buf);
}

string currentTimestamp() {
    time_t now = time(nullptr);
    tm *lt = localtime(&now);
    char buf[24];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", lt);
    return string(buf);
}

void resetDailyLimitIfNeeded(Account &acc, const string &today) {
    if (acc.lastWithdrawDate != today) {
        acc.dailyWithdrawn = 0.0;
        acc.lastWithdrawDate = today;
    }
}

void recordTransaction(Account &acc, const string &type, double amount, const string &note) {
    Transaction tx{currentTimestamp(), type, amount, note};
    acc.history.push_back(tx);
    if (acc.history.size() > 20) {
        acc.history.erase(acc.history.begin());
    }
}

bool deposit(Account &acc, double amount) {
    if (!(amount > 0)) return false;
    acc.balance += amount;
    recordTransaction(acc, "DEPOSIT", amount, "Cash Deposit");
    return true;
}

bool withdraw(Account &acc, double amount, const string &today, string *errMsg = nullptr) {
    if (!(amount > 0)) {
        if (errMsg) *errMsg = "Amount must be greater than zero.";
        return false;
    }
    if (amount > acc.balance) {
        if (errMsg) *errMsg = "Insufficient balance.";
        return false;
    }
    resetDailyLimitIfNeeded(acc, today);
    if (acc.dailyWithdrawn + amount > DAILY_WITHDRAW_LIMIT) {
        if (errMsg) *errMsg = "Exceeds daily withdrawal limit.";
        return false;
    }
    acc.balance -= amount;
    acc.dailyWithdrawn += amount;
    recordTransaction(acc, "WITHDRAW", amount, "Cash Withdrawal");
    return true;
}

bool transfer(Account &from, Account &to, double amount, string *errMsg = nullptr) {
    if (from.accountNumber == to.accountNumber) {
        if (errMsg) *errMsg = "Cannot transfer to the same account.";
        return false;
    }
    if (!(amount > 0)) {
        if (errMsg) *errMsg = "Amount must be greater than zero.";
        return false;
    }
    if (amount > from.balance) {
        if (errMsg) *errMsg = "Insufficient balance for transfer.";
        return false;
    }
    from.balance -= amount;
    to.balance += amount;
    recordTransaction(from, "TRANSFER_OUT", amount, "To Acc #" + to_string(to.accountNumber));
    recordTransaction(to, "TRANSFER_IN", amount, "From Acc #" + to_string(from.accountNumber));
    return true;
}

bool changePin(Account &acc, int oldPin, int newPin) {
    if (acc.pin != oldPin) return false;
    if (newPin < 1000 || newPin > 9999) return false;
    acc.pin = newPin;
    recordTransaction(acc, "PIN_CHANGE", 0.0, "PIN Updated");
    return true;
}

Account *findAccount(vector<Account> &accounts, int accNo) {
    for (auto &acc : accounts) {
        if (acc.accountNumber == accNo) return &acc;
    }
    return nullptr;
}

vector<Account> defaultAccounts() {
    string today = currentDate();
    return {
        {1001, "Ali Khan", 1234, 10000.0, 0.0, today, {}},
        {1002, "Sara Ahmed", 5678, 25000.0, 0.0, today, {}}
    };
}

void saveAccounts(const vector<Account> &accounts, const string &filename = DATA_FILE) {
    ofstream out(filename);
    if (!out) return;
    out << accounts.size() << '\n';
    for (const auto &acc : accounts) {
        out << acc.accountNumber << '|' << acc.holderName << '|' << acc.pin << '|'
            << fixed << setprecision(2) << acc.balance << '|'
            << acc.dailyWithdrawn << '|' << acc.lastWithdrawDate << '|'
            << acc.history.size() << '\n';
        for (const auto &tx : acc.history) {
            out << tx.timestamp << '|' << tx.type << '|' << fixed << setprecision(2)
                << tx.amount << '|' << tx.note << '\n';
        }
    }
}

vector<Account> loadAccounts(const string &filename = DATA_FILE) {
    ifstream in(filename);
    if (!in) {
        auto defaults = defaultAccounts();
        saveAccounts(defaults, filename);
        return defaults;
    }
    size_t count = 0;
    if (!(in >> count)) return defaultAccounts();
    in.ignore(numeric_limits<streamsize>::max(), '\n');

    vector<Account> accounts;
    for (size_t i = 0; i < count; ++i) {
        string line;
        if (!getline(in, line)) break;
        stringstream ss(line);
        string accNoStr, name, pinStr, balStr, dwStr, dateStr, txCountStr;
        getline(ss, accNoStr, '|');
        getline(ss, name, '|');
        getline(ss, pinStr, '|');
        getline(ss, balStr, '|');
        getline(ss, dwStr, '|');
        getline(ss, dateStr, '|');
        getline(ss, txCountStr, '|');

        Account acc{};
        acc.accountNumber = stoi(accNoStr);
        acc.holderName = name;
        acc.pin = stoi(pinStr);
        acc.balance = stod(balStr);
        acc.dailyWithdrawn = stod(dwStr);
        acc.lastWithdrawDate = dateStr;

        size_t txCount = stoul(txCountStr);
        for (size_t j = 0; j < txCount; ++j) {
            string txLine;
            if (!getline(in, txLine)) break;
            stringstream tss(txLine);
            Transaction tx;
            string amtStr;
            getline(tss, tx.timestamp, '|');
            getline(tss, tx.type, '|');
            getline(tss, amtStr, '|');
            getline(tss, tx.note, '|');
            tx.amount = stod(amtStr);
            acc.history.push_back(tx);
        }
        accounts.push_back(acc);
    }
    return accounts.empty() ? defaultAccounts() : accounts;
}

bool readInt(const string &prompt, int &value) {
    cout << prompt;
    while (!(cin >> value)) {
        if (cin.eof()) return false;
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Numbers only. " << prompt;
    }
    return true;
}

bool readDouble(const string &prompt, double &value) {
    cout << prompt;
    while (!(cin >> value)) {
        if (cin.eof()) return false;
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        cout << "Numbers only. " << prompt;
    }
    return true;
}

void printHeader(const Account &acc) {
    cout << "\n========================================\n";
    cout << "  WELCOME, " << acc.holderName << " (Acc #" << acc.accountNumber << ")\n";
    cout << "========================================\n";
}

void showMiniStatement(const Account &acc) {
    cout << "\n--- MINI STATEMENT (Recent) ---\n";
    if (acc.history.empty()) {
        cout << "No transactions yet.\n";
        return;
    }
    int start = acc.history.size() > 10 ? static_cast<int>(acc.history.size()) - 10 : 0;
    for (int i = static_cast<int>(acc.history.size()) - 1; i >= start; --i) {
        const auto &tx = acc.history[i];
        cout << tx.timestamp << " | " << left << setw(12) << tx.type
             << " | Rs " << right << setw(10) << fixed << setprecision(2) << tx.amount
             << " | " << tx.note << '\n';
    }
}

void selfCheck() {
    string today = "2026-12-25";
    Account a{1001, "Test A", 1234, 100.0, 0.0, today, {}};
    Account b{1002, "Test B", 5678, 50.0, 0.0, today, {}};

    assert(!withdraw(a, 200.0, today) && !withdraw(a, -5.0, today) && !deposit(a, 0.0) && a.balance == 100.0);
    assert(withdraw(a, 40.0, today) && deposit(a, 10.0) && a.balance == 70.0);
    assert(transfer(a, b, 20.0) && a.balance == 50.0 && b.balance == 70.0);
    assert(!transfer(a, a, 10.0));
    assert(changePin(a, 1234, 4321) && a.pin == 4321 && !changePin(a, 1234, 9999));

    Account big{1003, "Big", 1111, 100000.0, 0.0, today, {}};
    assert(withdraw(big, 50000.0, today));
    assert(!withdraw(big, 1.0, today));
}

int main() {
    selfCheck();
    vector<Account> accounts = loadAccounts();

    cout << "========================================\n";
    cout << "         SMART ATM BANKING SYSTEM       \n";
    cout << "========================================\n";
    cout << "Demo Accounts: 1001 (PIN: 1234) | 1002 (PIN: 5678)\n";

    int accNo = 0;
    if (!readInt("\nEnter Account Number: ", accNo)) return 0;
    Account *acc = findAccount(accounts, accNo);
    if (!acc) {
        cout << "Account not found.\n";
        return 0;
    }

    int pinInput = 0;
    for (int tries = 1;; ++tries) {
        if (!readInt("Enter 4-digit PIN: ", pinInput)) return 0;
        if (pinInput == acc->pin) break;
        if (tries == 3) {
            cout << "Card blocked due to 3 wrong attempts.\n";
            return 0;
        }
        cout << "Wrong PIN. Attempts left: " << (3 - tries) << '\n';
    }

    while (true) {
        printHeader(*acc);
        cout << "1. Check Balance\n"
             << "2. Deposit Cash\n"
             << "3. Withdraw Cash\n"
             << "4. Fast Cash (500 / 1000 / 5000 / 10000)\n"
             << "5. Fund Transfer\n"
             << "6. Mini Statement\n"
             << "7. Change PIN\n"
             << "8. Exit\n";

        int choice = 0;
        if (!readInt("Choice: ", choice) || choice == 8) break;

        if (choice == 1) {
            resetDailyLimitIfNeeded(*acc, currentDate());
            cout << fixed << setprecision(2)
                 << "Available Balance: Rs " << acc->balance << '\n'
                 << "Daily Limit Remaining: Rs " << (DAILY_WITHDRAW_LIMIT - acc->dailyWithdrawn) << '\n';
        } else if (choice == 2) {
            double amt = 0;
            if (!readDouble("Deposit Amount: Rs ", amt)) break;
            if (deposit(*acc, amt)) {
                saveAccounts(accounts);
                cout << fixed << setprecision(2) << "Deposited Rs " << amt << ". New Balance: Rs " << acc->balance << '\n';
            } else {
                cout << "Invalid amount.\n";
            }
        } else if (choice == 3) {
            double amt = 0;
            if (!readDouble("Withdraw Amount: Rs ", amt)) break;
            string err;
            if (withdraw(*acc, amt, currentDate(), &err)) {
                saveAccounts(accounts);
                cout << fixed << setprecision(2) << "Please take your cash: Rs " << amt << "\nRemaining Balance: Rs " << acc->balance << '\n';
            } else {
                cout << "Transaction failed: " << err << '\n';
            }
        } else if (choice == 4) {
            cout << "Fast Cash: 1) Rs 500  2) Rs 1000  3) Rs 5000  4) Rs 10000\n";
            int fc = 0;
            if (!readInt("Select option: ", fc)) break;
            double amounts[] = {500.0, 1000.0, 5000.0, 10000.0};
            if (fc < 1 || fc > 4) {
                cout << "Invalid Fast Cash option.\n";
            } else {
                string err;
                if (withdraw(*acc, amounts[fc - 1], currentDate(), &err)) {
                    saveAccounts(accounts);
                    cout << fixed << setprecision(2) << "Dispensed Rs " << amounts[fc - 1] << ". Balance: Rs " << acc->balance << '\n';
                } else {
                    cout << "Transaction failed: " << err << '\n';
                }
            }
        } else if (choice == 5) {
            int targetNo = 0;
            double amt = 0;
            if (!readInt("Recipient Account Number: ", targetNo)) break;
            Account *target = findAccount(accounts, targetNo);
            if (!target) {
                cout << "Recipient account not found.\n";
                continue;
            }
            if (!readDouble("Transfer Amount: Rs ", amt)) break;
            string err;
            if (transfer(*acc, *target, amt, &err)) {
                saveAccounts(accounts);
                cout << fixed << setprecision(2) << "Transferred Rs " << amt << " to " << target->holderName
                     << ". New Balance: Rs " << acc->balance << '\n';
            } else {
                cout << "Transfer failed: " << err << '\n';
            }
        } else if (choice == 6) {
            showMiniStatement(*acc);
        } else if (choice == 7) {
            int oldPin = 0, newPin = 0;
            if (!readInt("Current PIN: ", oldPin)) break;
            if (!readInt("New 4-digit PIN: ", newPin)) break;
            if (changePin(*acc, oldPin, newPin)) {
                saveAccounts(accounts);
                cout << "PIN changed successfully.\n";
            } else {
                cout << "Invalid current PIN or new PIN must be 4 digits (1000-9999).\n";
            }
        } else {
            cout << "Invalid choice.\n";
        }
    }

    saveAccounts(accounts);
    cout << "Thank you for banking with us!\n";
    return 0;
}
