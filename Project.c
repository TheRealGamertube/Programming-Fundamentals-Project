#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#define MAX_LOGIN_ATTEMPTS 3
#define INTEREST_RATE 0.05
#define USER_FILE "User_Details.txt"
#define ADMIN_FILE "Admin_Details.txt"
#define PENDING_FILE "Pending_Admins.txt"
#define ACCOUNT_FILE "Accounts.txt"
#define TRANSACTION_FILE "Transactions.txt"

char encryption_key[50];

void clear_input(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

bool read_int(int *out)
{
    if (scanf(" %d", out) != 1)
    {
        clear_input();
        return false;
    }
    return true;
}

bool read_amount(double *amount)
{
    if (scanf(" %lf", amount) != 1)
    {
        clear_input();
        printf("Error! Invalid amount\n");
        return false;
    }
    if (*amount <= 0)
    {
        printf("Error! Amount must be greater than 0\n");
        return false;
    }
    return true;
}

/* ---------- Cipher ---------- */

void make_salt(char salt[])
{
    for (int j = 0; j < 16; j++)
        salt[j] = rand() % 26 + 'a';
    salt[16] = '\0';
}

/* result = salt + text + salt. Each character is shifted by the matching key character. */
void encrypt(char result[], char key[], unsigned char enc_text[])
{
    int key_counter = 0;
    int key_length = strlen(key);
    int length = strlen(result);
    int sum;

    for (int i = 0; i < length; i++)
    {
        sum = (unsigned char)key[key_counter] + (unsigned char)result[i];
        enc_text[i] = sum % 256;

        if (key_counter < key_length - 1)
            key_counter = key_counter + 1;
        else
            key_counter = 0;
    }
}

bool decrypt(char enc_word[], char dec_text[], int length, char key[])
{
    int key_length = strlen(key);
    int key_counter = 16 % key_length;
    int sum;

    for (int i = 16; i < length + 16; i++)
    {
        sum = (unsigned char)enc_word[i] - (unsigned char)key[key_counter];
        dec_text[i - 16] = (sum + 256) % 256;

        if (key_counter < key_length - 1)
            key_counter = key_counter + 1;
        else
            key_counter = 0;
    }
    dec_text[length] = '\0';

    for (int i = 0; i < 16; i++)
    {
        int end = length + 16 + i;
        int first = ((unsigned char)enc_word[i] - (unsigned char)key[i % key_length] + 256) % 256;
        int last = ((unsigned char)enc_word[end] - (unsigned char)key[end % key_length] + 256) % 256;
        if (first != last)
            return false;
    }
    return true;
}

void write_file_line(FILE *fptr, const char *text)
{
    char salt[17], result[400];
    unsigned char enc_text[400];

    make_salt(salt);
    strcpy(result, salt);
    strcat(result, text);
    strcat(result, salt);

    encrypt(result, encryption_key, enc_text);

    int length = strlen(result);
    for (int i = 0; i < length; i++)
        fprintf(fptr, "%02X", enc_text[i]);
    fprintf(fptr, "\n");
}

bool read_file_line(FILE *fptr, char *line, int size)
{
    char hex[800], enc_word[400], text[400];

    if (fgets(hex, sizeof(hex), fptr) == NULL)
        return false;

    hex[strcspn(hex, "\n")] = '\0';
    int total = strlen(hex) / 2;
    if (total < 32 || total > 399)
        return false;

    for (int i = 0; i < total; i++)
    {
        unsigned int value = 0;
        sscanf(hex + i * 2, "%2x", &value);
        enc_word[i] = value;
    }

    if (!decrypt(enc_word, text, total - 32, encryption_key))
    {
        printf("Error! Wrong key or damaged data file\n");
        exit(1);
    }

    strncpy(line, text, size - 1);
    line[size - 1] = '\0';
    return true;
}

void check_file_key(const char *filename)
{
    FILE *fptr = fopen(filename, "r");
    if (fptr == NULL)
        return;

    char line[300];
    read_file_line(fptr, line, sizeof(line));
    fclose(fptr);
}

bool record_exists(const char *filename, int lines_per_record, const char *key)
{
    FILE *fptr = fopen(filename, "r");
    if (fptr == NULL)
        return false;

    char line[100];
    int line_number = 0;
    bool found = false;

    while (read_file_line(fptr, line, sizeof(line)))
    {
        if (line_number % lines_per_record == 0)
        {
            if (strcmp(line, key) == 0)
            {
                found = true;
                break;
            }
        }
        line_number++;
    }
    fclose(fptr);
    return found;
}

bool check_credentials(const char *filename, int lines_per_record,
                       int password_index, const char *id, const char *password)
{
    FILE *fptr = fopen(filename, "r");
    if (fptr == NULL)
        return false;

    char line[100];
    int line_number = 0;
    bool id_matches = false;
    bool ok = false;

    while (read_file_line(fptr, line, sizeof(line)))
    {
        int pos = line_number % lines_per_record;

        if (pos == 0)
            id_matches = (strcmp(line, id) == 0);
        else if (pos == password_index && id_matches && strcmp(line, password) == 0)
        {
            ok = true;
            break;
        }
        line_number++;
    }
    fclose(fptr);
    return ok;
}

FILE *open_for_append(const char *filename)
{
    FILE *fptr = NULL;
    int open_attempts = 0;
    while (fptr == NULL && open_attempts < 3)
    {
        fptr = fopen(filename, "a");
        open_attempts++;
    }
    return fptr;
}

void remove_record(const char *filename, int lines_per_record, const char *key)
{
    FILE *in = fopen(filename, "r");
    FILE *out = fopen("Temp.txt", "w");
    if (in == NULL || out == NULL)
    {
        printf("Error! Could not update file\n");
        return;
    }

    char line[100];
    int line_number = 0;
    bool skip = false;

    while (read_file_line(in, line, sizeof(line)))
    {
        if (line_number % lines_per_record == 0)
            skip = (strcmp(line, key) == 0);

        if (!skip)
            write_file_line(out, line);

        line_number++;
    }
    fclose(in);
    fclose(out);
    remove(filename);
    rename("Temp.txt", filename);
}

void update_record_field(const char *filename, int lines_per_record, const char *key,
                         int position, const char *new_value)
{
    FILE *in = fopen(filename, "r");
    FILE *out = fopen("Temp.txt", "w");
    if (in == NULL || out == NULL)
    {
        printf("Error! Could not update file\n");
        return;
    }

    char line[100];
    int line_number = 0;
    bool id_matches = false;

    while (read_file_line(in, line, sizeof(line)))
    {
        int pos = line_number % lines_per_record;

        if (pos == 0)
            id_matches = (strcmp(line, key) == 0);

        if (pos == position && id_matches)
            write_file_line(out, new_value);
        else
            write_file_line(out, line);

        line_number++;
    }
    fclose(in);
    fclose(out);
    remove(filename);
    rename("Temp.txt", filename);
}

bool username_taken(const char *username)
{
    if (record_exists(USER_FILE, 5, username))
        return true;

    FILE *fptr = fopen(TRANSACTION_FILE, "r");
    if (fptr == NULL)
        return false;

    char line[250], owner[50];
    bool found = false;

    while (read_file_line(fptr, line, sizeof(line)))
    {
        if (sscanf(line, "%49[^|]", owner) == 1 && strcmp(owner, username) == 0)
        {
            found = true;
            break;
        }
    }
    fclose(fptr);
    return found;
}

void add_account(const char *username, const char *type)
{
    FILE *fptr = open_for_append(ACCOUNT_FILE);
    if (fptr != NULL)
    {
        write_file_line(fptr, username);
        write_file_line(fptr, type);
        write_file_line(fptr, "0.00");
        fclose(fptr);
    }
}

double get_balance(const char *username)
{
    FILE *fptr = fopen(ACCOUNT_FILE, "r");
    if (fptr == NULL)
        return -1;

    char line[100];
    int line_number = 0;
    bool id_matches = false;
    double balance = -1;

    while (read_file_line(fptr, line, sizeof(line)))
    {
        int pos = line_number % 3;

        if (pos == 0)
            id_matches = (strcmp(line, username) == 0);
        else if (pos == 2 && id_matches)
        {
            balance = atof(line);
            break;
        }
        line_number++;
    }
    fclose(fptr);
    return balance;
}

void set_balance(const char *username, double new_balance)
{
    char balance_text[30];
    sprintf(balance_text, "%.2f", new_balance);
    update_record_field(ACCOUNT_FILE, 3, username, 2, balance_text);
}

void get_account_type(const char *username, char *type)
{
    FILE *fptr = fopen(ACCOUNT_FILE, "r");
    strcpy(type, "Unknown");
    if (fptr == NULL)
        return;

    char line[100];
    int line_number = 0;
    bool id_matches = false;

    while (read_file_line(fptr, line, sizeof(line)))
    {
        int pos = line_number % 3;

        if (pos == 0)
            id_matches = (strcmp(line, username) == 0);
        else if (pos == 1 && id_matches)
        {
            strcpy(type, line);
            break;
        }
        line_number++;
    }
    fclose(fptr);
}

/* Saves: username|type|amount|balance|time|note */
void save_transaction(const char *username, const char *type, double amount,
                      double balance, const char *note)
{
    FILE *fptr = open_for_append(TRANSACTION_FILE);
    if (fptr != NULL)
    {
        char when[30], record[300];
        time_t now = time(NULL);
        strftime(when, sizeof(when), "%Y-%m-%d %H:%M", localtime(&now));

        sprintf(record, "%s|%s|%.2f|%.2f|%s|%s", username, type, amount, balance, when, note);
        write_file_line(fptr, record);
        fclose(fptr);
    }
}

void check_balance(const char *username)
{
    double balance = get_balance(username);
    printf("Current balance: Rs. %.2f\n", balance);
}

void deposit(const char *username)
{
    double amount;

    printf("Enter amount to deposit: ");
    if (!read_amount(&amount))
        return;

    double balance = get_balance(username) + amount;
    set_balance(username, balance);
    save_transaction(username, "DEPOSIT", amount, balance, "Cash deposit");
    printf("Deposit successful. New balance: Rs. %.2f\n", balance);
}

void withdraw(const char *username)
{
    double amount;

    printf("Enter amount to withdraw: ");
    if (!read_amount(&amount))
        return;

    double balance = get_balance(username);
    if (amount > balance)
    {
        printf("Insufficient funds. Available balance: Rs. %.2f\n", balance);
        return;
    }

    balance = balance - amount;
    set_balance(username, balance);
    save_transaction(username, "WITHDRAW", amount, balance, "Cash withdrawal");
    printf("Withdrawal successful. New balance: Rs. %.2f\n", balance);
}

void transfer(const char *username)
{
    char recipient[50], password[20], answer;
    double amount;

    printf("Enter recipient's username: ");
    scanf("%49s", recipient);

    if (strcmp(recipient, username) == 0)
    {
        printf("Error! You cannot transfer money to yourself\n");
        return;
    }
    if (!record_exists(ACCOUNT_FILE, 3, recipient))
    {
        printf("Error! Recipient account not found\n");
        return;
    }

    printf("Enter amount to transfer: ");
    if (!read_amount(&amount))
        return;

    double my_balance = get_balance(username);
    if (amount > my_balance)
    {
        printf("Insufficient funds. Available balance: Rs. %.2f\n", my_balance);
        return;
    }

    printf("Enter your password to confirm: ");
    scanf("%19s", password);
    if (!check_credentials(USER_FILE, 5, 4, username, password))
    {
        printf("Incorrect password. Transfer cancelled\n");
        return;
    }

    printf("Transfer Rs. %.2f to %s? (y/n): ", amount, recipient);
    scanf(" %c", &answer);
    if (answer != 'y' && answer != 'Y')
    {
        printf("Transfer cancelled\n");
        return;
    }

    double their_balance = get_balance(recipient);
    my_balance = my_balance - amount;
    their_balance = their_balance + amount;
    set_balance(username, my_balance);
    set_balance(recipient, their_balance);

    char note[100];
    sprintf(note, "Transfer to %s", recipient);
    save_transaction(username, "TRANSFER_OUT", amount, my_balance, note);
    sprintf(note, "Transfer from %s", username);
    save_transaction(recipient, "TRANSFER_IN", amount, their_balance, note);

    printf("Transfer successful. New balance: Rs. %.2f\n", my_balance);
}

void transaction_history(const char *username, bool show_all)
{
    FILE *fptr = fopen(TRANSACTION_FILE, "r");
    if (fptr == NULL)
    {
        printf("No transactions yet\n");
        return;
    }

    char line[250], owner[50], type[20], when[30], note[100];
    double amount, balance;
    int count = 0;

    printf("\n%-12s %-13s %-10s %-10s %-17s %s\n", "User", "Type", "Amount", "Balance", "Time", "Details");
    while (read_file_line(fptr, line, sizeof(line)))
    {
        if (sscanf(line, "%49[^|]|%19[^|]|%lf|%lf|%29[^|]|%99[^\n]", owner, type, &amount, &balance, when, note) == 6)
        {
            if (show_all || strcmp(owner, username) == 0)
            {
                printf("%-12s %-13s %-10.2f %-10.2f %-17s %s\n", owner, type, amount, balance, when, note);
                count++;
            }
        }
    }
    fclose(fptr);

    if (count == 0)
        printf("No transactions yet\n");
}

void account_details(const char *username)
{
    FILE *fptr = fopen(USER_FILE, "r");
    if (fptr == NULL)
    {
        printf("Error! Could not read account details\n");
        return;
    }

    char line[100], type[20];
    int line_number = 0;
    bool id_matches = false;

    printf("\n--- Account Details ---\n");
    printf("Username     : %s\n", username);

    while (read_file_line(fptr, line, sizeof(line)))
    {
        int pos = line_number % 5;

        if (pos == 0)
            id_matches = (strcmp(line, username) == 0);
        else if (pos == 1 && id_matches)
            printf("First name   : %s\n", line);
        else if (pos == 2 && id_matches)
            printf("Last name    : %s\n", line);
        else if (pos == 3 && id_matches)
            printf("Age          : %s\n", line);

        line_number++;
    }
    fclose(fptr);

    get_account_type(username, type);
    printf("Account type : %s\n", type);
    printf("Balance      : Rs. %.2f\n", get_balance(username));
}

void edit_details(const char *username)
{
    int choice, new_age;
    char new_name[50], age_text[10];

    printf("\n--- Edit Details ---\n");
    printf("1.First name\n2.Last name\n3.Age\n4.Back\n");

    if (!read_int(&choice))
    {
        printf("Error! Invalid Input\n");
        return;
    }

    switch (choice)
    {
    case 1:
        printf("Enter your new first name: ");
        scanf(" %49[^\n]", new_name);
        update_record_field(USER_FILE, 5, username, 1, new_name);
        printf("First name updated\n");
        break;
    case 2:
        printf("Enter your new last name: ");
        scanf(" %49[^\n]", new_name);
        update_record_field(USER_FILE, 5, username, 2, new_name);
        printf("Last name updated\n");
        break;
    case 3:
        printf("Enter your new age: ");
        if (!read_int(&new_age) || new_age < 18 || new_age > 130)
        {
            printf("Error! Invalid age\n");
            return;
        }
        sprintf(age_text, "%i", new_age);
        update_record_field(USER_FILE, 5, username, 3, age_text);
        printf("Age updated\n");
        break;
    case 4:
        break;
    default:
        printf("Error! Invalid Input\n");
    }
}

void change_password(const char *username)
{
    char old_password[20], new_password[20], confirm_password[20];

    printf("Enter your current password: ");
    scanf("%19s", old_password);
    if (!check_credentials(USER_FILE, 5, 4, username, old_password))
    {
        printf("Incorrect password\n");
        return;
    }

    printf("Enter your new password: ");
    scanf("%19s", new_password);
    printf("Confirm your new password: ");
    scanf("%19s", confirm_password);

    if (strcmp(new_password, confirm_password) != 0)
    {
        printf("Passwords don't match. Password not changed\n");
        return;
    }

    update_record_field(USER_FILE, 5, username, 4, new_password);
    printf("Password changed successfully\n");
}

void delete_account(const char *username)
{
    save_transaction(username, "CLOSED", get_balance(username), 0, "Account closed");
    remove_record(USER_FILE, 5, username);
    remove_record(ACCOUNT_FILE, 3, username);
}

bool close_account(const char *username)
{
    char password[20], answer;

    printf("Enter your password to confirm: ");
    scanf("%19s", password);
    if (!check_credentials(USER_FILE, 5, 4, username, password))
    {
        printf("Incorrect password\n");
        return false;
    }

    printf("Rs. %.2f will be paid out in cash.\n", get_balance(username));
    printf("Close your account permanently? (y/n): ");
    scanf(" %c", &answer);
    if (answer != 'y' && answer != 'Y')
    {
        printf("Account not closed\n");
        return false;
    }

    delete_account(username);
    printf("Account closed. Goodbye\n");
    return true;
}

void user_menu(const char *username)
{
    bool logged_in = true;
    int choice;

    if (!record_exists(ACCOUNT_FILE, 3, username))
        add_account(username, "Savings");

    while (logged_in)
    {
        printf("\n--- Welcome, %s ---\n", username);
        printf("1.Check Balance\n2.Deposit\n3.Withdraw\n4.Transfer Money\n5.Transaction History\n");
        printf("6.Account Details\n7.Edit Details\n8.Change Password\n9.Close Account\n10.Logout\n");

        if (!read_int(&choice))
        {
            printf("Error! Invalid Input\n");
            continue;
        }

        switch (choice)
        {
        case 1:
            check_balance(username);
            break;
        case 2:
            deposit(username);
            break;
        case 3:
            withdraw(username);
            break;
        case 4:
            transfer(username);
            break;
        case 5:
            transaction_history(username, false);
            break;
        case 6:
            account_details(username);
            break;
        case 7:
            edit_details(username);
            break;
        case 8:
            change_password(username);
            break;
        case 9:
            if (close_account(username))
                logged_in = false;
            break;
        case 10:
            printf("Logged out\n");
            logged_in = false;
            break;
        default:
            printf("Error! Invalid Input\n");
        }
    }
}

void get_user_details(const char *account_type)
{
    char username[50], first_name[50], last_name[50], password[20], confirm_password[20], age_text[10];
    int age;
    bool check_pw_flag = false;

    printf("Enter your first name: ");
    scanf(" %49[^\n]", first_name);
    printf("Enter your last name: ");
    scanf(" %49[^\n]", last_name);

    printf("Enter your age: ");
    if (!read_int(&age))
    {
        printf("Error! Invalid age\n");
        return;
    }

    if (age < 18)
    {
        printf("Ineligible for account creation\n");
    }
    else if (age > 130)
    {
        printf("Error!\n");
    }
    else
    {
        while (true)
        {
            printf("Choose a username: ");
            scanf("%49s", username);

            if (username_taken(username))
                printf("Username already taken, try another\n");
            else
                break;
        }

        while (check_pw_flag == false)
        {
            printf("Create a password: ");
            scanf("%19s", password);

            printf("Confirm your password: ");
            scanf("%19s", confirm_password);

            if (strcmp(password, confirm_password) == 0)
            {
                printf("Passwords match\n");
                check_pw_flag = true;

                FILE *fptr = open_for_append(USER_FILE);
                if (fptr != NULL)
                {
                    sprintf(age_text, "%i", age);
                    write_file_line(fptr, username);
                    write_file_line(fptr, first_name);
                    write_file_line(fptr, last_name);
                    write_file_line(fptr, age_text);
                    write_file_line(fptr, password);
                    fclose(fptr);
                    add_account(username, account_type);
                    printf("Account created successfully\n");
                }
                else
                {
                    printf("Could not open file\n");
                }
            }
            else
            {
                printf("Passwords don't match\n");
            }
        }
    }
}

void create_user_account()
{
    int acc_choice;
    bool acc_flag = false;

    while (acc_flag == false)
    {
        printf("Enter your preferred account type:\n1.Current\n2.Savings\n");
        if (!read_int(&acc_choice))
        {
            printf("Error! Invalid Input\n");
            continue;
        }

        switch (acc_choice)
        {
        case 1:
            acc_flag = true;
            get_user_details("Current");
            break;
        case 2:
            acc_flag = true;
            get_user_details("Savings");
            break;
        default:
            printf("Error! Invalid Input\n");
        }
    }
}

void user_login()
{
    char username[50], password[20];

    FILE *fptr = fopen(USER_FILE, "r");
    if (fptr == NULL)
    {
        printf("No accounts found\n");
        return;
    }
    fclose(fptr);

    printf("Enter your username: ");
    scanf("%49s", username);

    for (int attempt = 1; attempt <= MAX_LOGIN_ATTEMPTS; attempt++)
    {
        printf("Enter your password: ");
        scanf("%19s", password);

        if (check_credentials(USER_FILE, 5, 4, username, password))
        {
            printf("Login Successful\n");
            user_menu(username);
            return;
        }

        if (attempt < MAX_LOGIN_ATTEMPTS)
            printf("Login failed. (%i Attempts left) Please try again.\n",
                   MAX_LOGIN_ATTEMPTS - attempt);
    }
    printf("Login failed\n");
}

void get_admin_details()
{
    char employee_id[50], password[20], confirm_password[20];
    bool check_pw_flag = false;
    bool first_admin = false;

    FILE *check = fopen(ADMIN_FILE, "r");
    if (check == NULL)
        first_admin = true;
    else
        fclose(check);

    while (true)
    {
        printf("Enter your employee ID: ");
        scanf("%49s", employee_id);

        if (record_exists(ADMIN_FILE, 2, employee_id) || record_exists(PENDING_FILE, 2, employee_id))
            printf("Employee ID already registered or waiting for approval\n");
        else
            break;
    }

    while (check_pw_flag == false)
    {
        printf("Create a password: ");
        scanf("%19s", password);

        printf("Confirm your password: ");
        scanf("%19s", confirm_password);

        if (strcmp(password, confirm_password) == 0)
        {
            printf("Passwords match\n");
            check_pw_flag = true;

            FILE *fptr;
            if (first_admin)
                fptr = open_for_append(ADMIN_FILE);
            else
                fptr = open_for_append(PENDING_FILE);

            if (fptr != NULL)
            {
                write_file_line(fptr, employee_id);
                write_file_line(fptr, password);
                fclose(fptr);
                if (first_admin)
                    printf("Admin account created\n");
                else
                    printf("Request sent. An existing admin must approve it before you can log in\n");
            }
            else
            {
                printf("Could not open file\n");
            }
        }
        else
        {
            printf("Passwords don't match\n");
        }
    }
}

void view_all_accounts()
{
    FILE *fptr = fopen(ACCOUNT_FILE, "r");
    if (fptr == NULL)
    {
        printf("No accounts yet\n");
        return;
    }

    char username[100], type[100], balance[100];

    printf("\n%-15s %-10s %s\n", "Username", "Type", "Balance");
    while (read_file_line(fptr, username, sizeof(username)) &&
           read_file_line(fptr, type, sizeof(type)) &&
           read_file_line(fptr, balance, sizeof(balance)))
    {
        printf("%-15s %-10s Rs. %s\n", username, type, balance);
    }
    fclose(fptr);
}

void admin_close_account()
{
    char username[50], answer;

    printf("Enter username of the account to close: ");
    scanf("%49s", username);

    if (!record_exists(ACCOUNT_FILE, 3, username))
    {
        printf("Error! Account not found\n");
        return;
    }

    printf("Close the account of %s permanently? (y/n): ", username);
    scanf(" %c", &answer);
    if (answer != 'y' && answer != 'Y')
    {
        printf("Account not closed\n");
        return;
    }

    delete_account(username);
    printf("Account closed\n");
}

void add_interest()
{
    FILE *in = fopen(ACCOUNT_FILE, "r");
    FILE *out = fopen("Temp.txt", "w");
    if (in == NULL || out == NULL)
    {
        printf("Error! Could not add interest\n");
        return;
    }

    char username[100], type[100], balance_line[100], balance_text[30];
    int count = 0;

    while (read_file_line(in, username, sizeof(username)) &&
           read_file_line(in, type, sizeof(type)) &&
           read_file_line(in, balance_line, sizeof(balance_line)))
    {
        double balance = atof(balance_line);

        if (strcmp(type, "Savings") == 0 && balance > 0)
        {
            double interest = balance * INTEREST_RATE;
            balance = balance + interest;
            save_transaction(username, "INTEREST", interest, balance, "Savings interest");
            count++;
        }
        sprintf(balance_text, "%.2f", balance);
        write_file_line(out, username);
        write_file_line(out, type);
        write_file_line(out, balance_text);
    }
    fclose(in);
    fclose(out);
    remove(ACCOUNT_FILE);
    rename("Temp.txt", ACCOUNT_FILE);

    printf("Interest added to %i savings account(s)\n", count);
}

int count_pending_requests()
{
    FILE *fptr = fopen(PENDING_FILE, "r");
    if (fptr == NULL)
        return 0;

    char line[100];
    int lines = 0;
    while (read_file_line(fptr, line, sizeof(line)))
        lines++;
    fclose(fptr);
    return lines / 2;
}

void review_requests()
{
    int index = 0;
    int choice;

    while (true)
    {
        FILE *fptr = fopen(PENDING_FILE, "r");
        if (fptr == NULL)
        {
            printf("No pending requests\n");
            return;
        }

        char id[100], password[100];
        bool found = false;

        /* read the request at position 'index' */
        for (int i = 0; i <= index; i++)
            found = (read_file_line(fptr, id, sizeof(id)) && read_file_line(fptr, password, sizeof(password)));
        fclose(fptr);

        if (!found)
        {
            printf("No more pending requests\n");
            return;
        }

        printf("\nNew admin request - employee ID: %s\n", id);
        printf("1.Approve  2.Reject  3.Skip  4.Back\n");
        if (!read_int(&choice))
        {
            printf("Error! Invalid Input\n");
            continue;
        }

        if (choice == 1)
        {
            FILE *admin_file = open_for_append(ADMIN_FILE);
            if (admin_file != NULL)
            {
                write_file_line(admin_file, id);
                write_file_line(admin_file, password);
                fclose(admin_file);
                remove_record(PENDING_FILE, 2, id);
                printf("%s approved. They can log in now\n", id);
            }
            else
            {
                printf("Could not open file\n");
            }
        }
        else if (choice == 2)
        {
            remove_record(PENDING_FILE, 2, id);
            printf("%s rejected\n", id);
        }
        else if (choice == 3)
        {
            index++;
        }
        else if (choice == 4)
        {
            return;
        }
        else
        {
            printf("Error! Invalid Input\n");
        }
    }
}

void admin_menu()
{
    bool logged_in = true;
    int choice;

    while (logged_in)
    {
        int pending = count_pending_requests();

        printf("\n--- Admin Menu ---\n");
        if (pending > 0)
            printf("*** %i new admin request(s) waiting for approval ***\n", pending);
        printf("1.View All Accounts\n2.View All Transactions\n3.Close an Account\n");
        printf("4.Add Savings Interest\n5.Admin Requests (%i)\n6.Logout\n", pending);

        if (!read_int(&choice))
        {
            printf("Error! Invalid Input\n");
            continue;
        }

        switch (choice)
        {
        case 1:
            view_all_accounts();
            break;
        case 2:
            transaction_history("", true);
            break;
        case 3:
            admin_close_account();
            break;
        case 4:
            add_interest();
            break;
        case 5:
            review_requests();
            break;
        case 6:
            printf("Logged out\n");
            logged_in = false;
            break;
        default:
            printf("Error! Invalid Input\n");
        }
    }
}

void admin_login()
{
    char employee_id[50], password[20];

    FILE *fptr = fopen(ADMIN_FILE, "r");
    if (fptr == NULL)
    {
        printf("No admin accounts found\n");
        return;
    }
    fclose(fptr);

    printf("Enter your employee ID: ");
    scanf("%49s", employee_id);

    for (int attempt = 1; attempt <= MAX_LOGIN_ATTEMPTS; attempt++)
    {
        printf("Enter your password: ");
        scanf("%19s", password);

        if (check_credentials(ADMIN_FILE, 2, 1, employee_id, password))
        {
            printf("Login Successful\n");
            admin_menu();
            return;
        }

        if (attempt < MAX_LOGIN_ATTEMPTS)
            printf("Login failed. (%i Attempts left) Please try again.\n",
                   MAX_LOGIN_ATTEMPTS - attempt);
    }
    printf("Login failed\n");
}

int main(void)
{
    bool flag = false;
    int choice;

    srand((unsigned int)time(NULL));

    printf("Enter the encryption key: ");
    scanf(" %49[^\n]", encryption_key);

    check_file_key(USER_FILE);
    check_file_key(ADMIN_FILE);
    check_file_key(PENDING_FILE);
    check_file_key(ACCOUNT_FILE);
    check_file_key(TRANSACTION_FILE);

    while (flag == false)
    {
        printf("\n1.Create User Account\n2.Create Admin Account\n3.User Login\n4.Admin Login\n5.Exit\n");
        if (!read_int(&choice))
        {
            printf("Error! Invalid Input\n");
            continue;
        }

        switch (choice)
        {
        case 1:
            create_user_account();
            break;
        case 2:
            get_admin_details();
            break;
        case 3:
            user_login();
            break;
        case 4:
            admin_login();
            break;
        case 5:
            printf("Exited\n");
            flag = true;
            break;
        default:
            printf("Error! Invalid Input\n");
        }
    }
    return 0;
}
