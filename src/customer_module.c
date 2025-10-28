// File: banking_system/src/customer_module.c (FULL CODE - Phase 5, Step 1)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "../include/utils.h"

#define BUFFER_SIZE 256 

// --- Function Prototypes from db_manager.c ---
extern int get_account_by_id_and_lock(int account_id, Account *account, short lock_type);
extern int update_account_record(int account_id, const Account *account);
extern int add_transaction_record(int account_id, int type, double amount);
extern ssize_t read_record(int fd, void *buffer, size_t size, int record_index);
extern int get_record_count(int fd, size_t record_size);
extern int lock_record(int fd, int record_index, size_t size, short type);
extern int add_loan_application(int customer_id, double amount, const char *purpose); // New DB Helper
extern int add_feedback_entry(int customer_id, const char *message); // New DB Helper


// Helper function to return the transaction type as a string
const char* get_txn_type_string(int type) {
    switch (type) {
        case TXN_DEPOSIT: return "DEPOSIT";
        case TXN_WITHDRAW: return "WITHDRAW";
        case TXN_TRANSFER_OUT: return "TRANSFER_OUT";
        case TXN_TRANSFER_IN: return "TRANSFER_IN";
        case TXN_LOAN_DISBURSAL: return "LOAN_DISB";
        default: return "UNKNOWN";
    }
}

// --- PHASE 5, STEP 1: Apply Loan / Add Feedback ---

/* * Handles a customer applying for a loan.
 * Command Format: "APPLY_LOAN <amount> <purpose>"
 */
char* handle_apply_loan(int customer_id, const char *command) {
    static char response[256];
    double amount;
    char purpose[100];
    
    if (sscanf(command, "APPLY_LOAN %lf %s", &amount, purpose) != 2 || amount <= 0) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format. Use: APPLY_LOAN <amount> <purpose>\n");
        return response;
    }
    
    // Ensure purpose is null-terminated
    purpose[sizeof(purpose) - 1] = '\0';

    if (add_loan_application(customer_id, amount, purpose) > 0) {
        snprintf(response, sizeof(response), "SUCCESS: Loan application for %.2f submitted.\n", amount);
    } else {
        snprintf(response, sizeof(response), "ERROR: Loan application failed (Internal).\n");
    }

    return response;
}

/* * Handles a customer submitting feedback.
 * Command Format: "ADD_FEEDBACK <message>"
 */
char* handle_add_feedback(int customer_id, const char *command) {
    static char response[256];
    char message[256];
    
    // Use sscanf to capture the message, then overwrite with buffer content
    // This is a common workaround in C for variable-length command messages.
    // The message is whatever follows "ADD_FEEDBACK ".
    const char *message_start = strstr(command, "ADD_FEEDBACK");
    if (!message_start) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format.\n");
        return response;
    }
    
    // Move past the command keyword and spaces
    message_start += strlen("ADD_FEEDBACK");
    while(*message_start == ' ') message_start++;
    
    // Copy the rest as the message
    strncpy(message, message_start, sizeof(message) - 1);
    message[sizeof(message) - 1] = '\0';
    
    if (strlen(message) < 5) {
        snprintf(response, sizeof(response), "ERROR: Feedback message is too short.\n");
        return response;
    }

    if (add_feedback_entry(customer_id, message) > 0) {
        snprintf(response, sizeof(response), "SUCCESS: Feedback submitted.\n");
    } else {
        snprintf(response, sizeof(response), "ERROR: Feedback submission failed (Internal).\n");
    }

    return response;
}


// --- Existing Customer Functions (VIEW_HISTORY, VIEW_BALANCE, DEPOSIT/WITHDRAW) ---

/* * Handles the View Transaction History operation. (Existing) */
char* handle_view_history(int customer_id) {
    char *response = (char*)malloc(BUFFER_SIZE * 5); 
    if (response == NULL) return "ERROR: Memory allocation failure.\n";
    response[0] = '\0';
    
    int txn_fd = open("./data/transactions.dat", O_RDONLY);
    if (txn_fd == -1) {
        strcpy(response, "ERROR: Cannot open transaction file.\n");
        return response;
    }

    lock_record(txn_fd, 0, 0, F_RDLCK);

    Transaction txn;
    int record_index = 1;
    int found_count = 0;
    
    char temp_line[128];
    strcat(response, "SUCCESS: Transaction History:\n");
    strcat(response, "--------------------------------------------------------\n");
    strcat(response, "| ID | Type           | Amount    | Date/Time\n");
    strcat(response, "--------------------------------------------------------\n");

    while (read_record(txn_fd, &txn, sizeof(Transaction), record_index) > 0) {
        if (txn.account_id == customer_id) {
            found_count++;
            
            char *time_str = ctime(&txn.timestamp);
            if (time_str) time_str[strlen(time_str) - 1] = '\0';

            snprintf(temp_line, sizeof(temp_line), 
                     "| %-2d | %-14s | %-9.2f | %s\n",
                     found_count, 
                     get_txn_type_string(txn.type), 
                     txn.amount, 
                     (time_str ? time_str : "N/A"));
            
            if (strlen(response) + strlen(temp_line) >= BUFFER_SIZE * 5) { break; }
            strcat(response, temp_line);
        }
        record_index++;
    }
    
    strcat(response, "--------------------------------------------------------\n");
    
    if (found_count == 0) {
         char short_msg[100];
         snprintf(short_msg, sizeof(short_msg), "SUCCESS: No transactions found for customer ID %d.\n", customer_id);
         
         static char final_response_static[BUFFER_SIZE * 5];
         strncpy(final_response_static, short_msg, sizeof(final_response_static) - 1);
         final_response_static[sizeof(final_response_static) - 1] = '\0';
         free(response);
         return final_response_static;
    }

    lock_record(txn_fd, 0, 0, F_UNLCK);
    close(txn_fd);
    
    static char final_response[BUFFER_SIZE * 5];
    strncpy(final_response, response, sizeof(final_response) - 1);
    final_response[sizeof(final_response) - 1] = '\0';
    free(response);
    return final_response;
}


/* * Handles the View Account Balance operation. (Existing) */
char* handle_view_balance(int customer_id) {
    static char response[256]; 
    Account account;
    int lock_status = get_account_by_id_and_lock(customer_id, &account, F_WRLCK);
    
    if (lock_status <= 0) {
        get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
        snprintf(response, sizeof(response), "ERROR: Account not found or inactive.\n");
        return response;
    }
    
    get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
    snprintf(response, sizeof(response), "SUCCESS: Current Balance: %.2f.\n", account.balance);
    return response;
}


/* * Handles Deposit and Withdraw operations. (Existing) */
char* handle_deposit_withdraw(int customer_id, const char *command) {
    static char response[256]; 
    char action[10];
    double amount;
    
    if (sscanf(command, "%s %lf", action, &amount) != 2 || amount <= 0) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format or amount.\n");
        return response;
    }

    Account account;
    int lock_status = get_account_by_id_and_lock(customer_id, &account, F_WRLCK);
    
    if (lock_status <= 0) {
        snprintf(response, sizeof(response), "ERROR: Account not found, inactive, or locking failed.\n");
        return response;
    }

    // --- CRITICAL SECTION START ---

    if (strcmp(action, "DEPOSIT") == 0) {
        account.balance += amount;
        update_account_record(customer_id, &account);
        add_transaction_record(customer_id, TXN_DEPOSIT, amount);
        snprintf(response, sizeof(response), "SUCCESS: Deposited %.2f. New Balance: %.2f.\n", amount, account.balance);
    
    } else if (strcmp(action, "WITHDRAW") == 0) {
        if (account.balance < amount) {
            snprintf(response, sizeof(response), "ERROR: Insufficient balance (%.2f) to withdraw %.2f.\n", account.balance, amount);
        } else {
            account.balance -= amount;
            update_account_record(customer_id, &account);
            add_transaction_record(customer_id, TXN_WITHDRAW, amount);
            snprintf(response, sizeof(response), "SUCCESS: Withdrew %.2f. New Balance: %.2f.\n", amount, account.balance);
        }
    } else {
         snprintf(response, sizeof(response), "ERROR: Invalid transaction type.\n");
    }

    // --- CRITICAL SECTION END ---
    
    get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);

    return response;
}