// File: banking_system/include/utils.h (FULL CODE - Phase 5 Struct Fix)

#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h> 

// Role Definitions
#define ROLE_CUSTOMER 1
#define ROLE_EMPLOYEE 2
#define ROLE_MANAGER 3
#define ROLE_ADMINISTRATOR 4

// Transaction Types
#define TXN_DEPOSIT 1
#define TXN_WITHDRAW 2
#define TXN_TRANSFER_OUT 3
#define TXN_TRANSFER_IN 4
#define TXN_LOAN_DISBURSAL 5

// Loan Statuses
#define LOAN_STATUS_PENDING 1
#define LOAN_STATUS_APPROVED 2
#define LOAN_STATUS_REJECTED 3


// --- Core Data Structures ---

// User Struct (Fixed size)
typedef struct {
    int user_id;         
    char password[20];   
    int role;            
    char name[50];
    int age;
    char address[100];
    int is_logged_in;    
} User;

// Account Struct (Fixed size)
typedef struct {
    int account_id;      
    double balance;      
    int is_active;       
} Account;

// Transaction Struct (Fixed size)
typedef struct {
    int transaction_id; // Unique Transaction ID (omitted for now)
    int account_id;
    int type;           // TXN_DEPOSIT, TXN_WITHDRAW, etc.
    double amount;
    time_t timestamp;   // Time of transaction
} Transaction;

// Loan Struct (Fixed size) - NEW
typedef struct {
    int loan_id;
    int customer_id;
    double amount;
    char purpose[100];
    int status; // LOAN_STATUS_PENDING, etc.
    int assigned_to_employee_id; // 0 if unassigned
    time_t application_time;
} Loan;

// Feedback Struct (Fixed size) - NEW
typedef struct {
    int feedback_id;
    int customer_id;
    char message[200];
    int review_status; // 0: Unreviewed, 1: Reviewed
    char action_taken[100]; // Manager/Admin response
} Feedback;


// --- Function Prototypes (Implemented in src/db_manager.c) ---
int get_record_count(int fd, size_t record_size);
ssize_t read_record(int fd, void *buffer, size_t size, int record_index);
ssize_t write_record(int fd, void *data, size_t size, int record_index);
ssize_t append_record(int fd, void *data, size_t size);

int lock_record(int fd, int record_index, size_t size, short type); 
int authenticate_user(int user_id, const char *password);
int get_user_by_index(int index, User *user);

// Admin/Creation functions
extern int add_user(int role, const char *name, int age, const char *address, const char *password);
extern int add_account(int customer_id);

// NEW TRANSACTION PROTOTYPES
int get_account_by_id_and_lock(int account_id, Account *account, short lock_type);
int update_account_record(int account_id, const Account *account);
int add_transaction_record(int account_id, int type, double amount);

// NEW LOAN/FEEDBACK PROTOTYPES (Implemented in db_manager.c)
int add_loan_application(int customer_id, double amount, const char *purpose); 
int add_feedback_entry(int customer_id, const char *message); 

#endif // UTILS_H