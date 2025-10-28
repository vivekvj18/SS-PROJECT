// File: banking_system/src/employee_module.c (FULL CODE - Phase 5, Step 2 Final)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../include/utils.h"

#define BUFFER_SIZE 256 

// --- Function Prototypes from db_manager.c ---
extern ssize_t read_record(int fd, void *buffer, size_t size, int record_index);
extern int get_record_count(int fd, size_t record_size);
extern int lock_record(int fd, int record_index, size_t size, short type);
extern int get_loan_by_index_and_lock(int index, Loan *loan, short lock_type); 
extern int update_loan_record(int loan_id, const Loan *loan);
extern int update_account_and_log_disbursal(int customer_id, double amount); // For approval
extern int get_user_by_id(int user_id, User *user);


/* * Handles the employee viewing loan applications assigned to them.
 * Command Format: "VIEW_ASSIGNED_LOANS"
 */
char* handle_view_assigned_loans(int employee_id) {
    char *response = (char*)malloc(BUFFER_SIZE * 5); 
    if (response == NULL) return "ERROR: Memory allocation failure.\n";
    response[0] = '\0';
    
    int loan_fd = open("./data/loans.dat", O_RDONLY);
    if (loan_fd == -1) {
        strcpy(response, "SUCCESS: No loan applications found.\n");
        return response;
    }

    lock_record(loan_fd, 0, 0, F_RDLCK);

    Loan loan;
    int record_index = 1;
    int found_count = 0;
    
    strcat(response, "SUCCESS: Loans Assigned to You:\n");
    strcat(response, "----------------------------------------------------------------------------------\n");
    strcat(response, "| Index | Cust ID | Amount    | Status  | Purpose\n");
    strcat(response, "----------------------------------------------------------------------------------\n");

    while (read_record(loan_fd, &loan, sizeof(Loan), record_index) > 0) {
        if (loan.assigned_to_employee_id == employee_id) {
            found_count++;
            
            char purpose_clean[30];
            strncpy(purpose_clean, loan.purpose, 29);
            purpose_clean[29] = '\0'; // Truncate purpose for display
            
            char temp_line[150];
            snprintf(temp_line, sizeof(temp_line), 
                     "| %-5d | %-7d | %-9.2f | %-7s | %s\n",
                     record_index, // Using the file index for processing command
                     loan.customer_id, 
                     loan.amount, 
                     (loan.status == LOAN_STATUS_PENDING ? "PENDING" : (loan.status == LOAN_STATUS_APPROVED ? "APPVD" : "REJTD")),
                     purpose_clean);
            
            if (strlen(response) + strlen(temp_line) >= BUFFER_SIZE * 5) break; 
            strcat(response, temp_line);
        }
        record_index++;
    }
    
    strcat(response, "----------------------------------------------------------------------------------\n");
    
    if (found_count == 0) {
         snprintf(response, 100, "SUCCESS: No pending loans assigned to employee %d.\n", employee_id);
    }

    lock_record(loan_fd, 0, 0, F_UNLCK);
    close(loan_fd);
    
    static char final_response[BUFFER_SIZE * 5];
    strncpy(final_response, response, sizeof(final_response) - 1);
    final_response[sizeof(final_response) - 1] = '\0';
    free(response);
    return final_response;
}


/* * Handles the processing (Approval/Rejection) of a loan application.
 * Command Format: "PROCESS_LOAN <file_index> <APPROVE/REJECT>"
 */
char* handle_process_loan(int employee_id, const char *command) {
    static char response[256];
    char action[10];
    int file_index;
    
    if (sscanf(command, "PROCESS_LOAN %d %s", &file_index, action) != 2 || 
        (strcmp(action, "APPROVE") != 0 && strcmp(action, "REJECT") != 0)) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format. Use: PROCESS_LOAN <index> <APPROVE/REJECT>\n");
        return response;
    }
    
    Loan loan;
    int status_to_set = (strcmp(action, "APPROVE") == 0) ? LOAN_STATUS_APPROVED : LOAN_STATUS_REJECTED;

    // 1. Acquire Exclusive Lock on the specific Loan Record
    int lock_status = get_loan_by_index_and_lock(file_index, &loan, F_WRLCK);
    
    if (lock_status <= 0) {
        snprintf(response, sizeof(response), "ERROR: Loan at index %d not found or locking failed.\n", file_index);
        return response;
    }

    // Authorization Check: Must be assigned to this employee
    if (loan.assigned_to_employee_id != employee_id) {
         get_loan_by_index_and_lock(file_index, NULL, F_UNLCK);
         snprintf(response, sizeof(response), "ERROR: Loan %d is not assigned to you.\n", file_index);
         return response;
    }
    
    // Status Check: Must be pending
    if (loan.status != LOAN_STATUS_PENDING) {
         get_loan_by_index_and_lock(file_index, NULL, F_UNLCK);
         snprintf(response, sizeof(response), "ERROR: Loan %d is already processed.\n", file_index);
         return response;
    }

    // 2. Perform Processing
    loan.status = status_to_set;
    
    if (status_to_set == LOAN_STATUS_APPROVED) {
        // CRITICAL: Update account balance and log the loan disbursement
        if (update_account_and_log_disbursal(loan.customer_id, loan.amount) < 0) {
            get_loan_by_index_and_lock(file_index, NULL, F_UNLCK);
            snprintf(response, sizeof(response), "FATAL: Approved loan %d, but account disbursement failed.\n", file_index);
            return response;
        }
    }

    // 3. Update the Loan Record
    if (update_loan_record(loan.loan_id, &loan) < 0) {
        get_loan_by_index_and_lock(file_index, NULL, F_UNLCK);
        snprintf(response, sizeof(response), "FATAL: Status change failed for loan %d.\n", file_index);
        return response;
    }
    
    // 4. Release the Lock
    get_loan_by_index_and_lock(file_index, NULL, F_UNLCK);

    snprintf(response, sizeof(response), "SUCCESS: Loan %d status set to %s. Amount: %.2f.\n", 
             file_index, action, loan.amount);

    return response;
}