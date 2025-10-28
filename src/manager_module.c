// File: banking_system/src/manager_module.c (FULL CODE - Phase 5, Step 2 Final)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../include/utils.h"

#define BUFFER_SIZE 256 

// --- Function Prototypes from db_manager.c ---
extern int get_account_by_id_and_lock(int account_id, Account *account, short lock_type);
extern int update_account_record(int account_id, const Account *account);
extern ssize_t read_record(int fd, void *buffer, size_t size, int record_index);
extern int get_record_count(int fd, size_t record_size);
extern int lock_record(int fd, int record_index, size_t size, short type);
extern int update_feedback_record(int file_index, const Feedback *feedback); // Now defined in db_manager.c
extern int get_user_by_id(int user_id, User *user);

// --- Existing Manager Function: Account Status Change ---

/* * Handles activation or deactivation of a customer account.
 * Expected Command Format: "ACTIVATE 1004" or "DEACTIVATE 1004"
 */
char* handle_account_status_change(const char *command) {
    static char response[256];
    char action[15];
    int customer_id;
    int status_to_set;
    
    // Parse action and ID
    if (sscanf(command, "%s %d", action, &customer_id) != 2) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format.\n");
        return response;
    }

    if (strcmp(action, "ACTIVATE") == 0) {
        status_to_set = 1;
    } else if (strcmp(action, "DEACTIVATE") == 0) {
        status_to_set = 0;
    } else {
        snprintf(response, sizeof(response), "ERROR: Invalid status action.\n");
        return response;
    }

    Account account;
    int record_index;

    // 1. Acquire Exclusive Lock on the Account Record (BLOCKING)
    record_index = get_account_by_id_and_lock(customer_id, &account, F_WRLCK);
    
    if (record_index <= 0) {
        snprintf(response, sizeof(response), "ERROR: Customer ID %d not found or internal locking failure.\n", customer_id);
        return response;
    }

    // 2. Perform status update (CRITICAL SECTION)
    account.is_active = status_to_set;

    if (update_account_record(customer_id, &account) < 0) {
        get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
        snprintf(response, sizeof(response), "FATAL ERROR: Failed to write account status update.\n");
        return response;
    }
    
    // 3. Release the Lock
    get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);

    snprintf(response, sizeof(response), "SUCCESS: Account %d status changed to %s.\n", 
             customer_id, (status_to_set == 1 ? "ACTIVE" : "DEACTIVATED"));

    return response;
}

// --- PHASE 5, STEP 2: Manager Review Feedback ---

/* * Handles the manager viewing and responding to customer feedback.
 * Command Format 1 (View): "REVIEW_FEEDBACK"
 * Command Format 2 (Action): "REVIEW_FEEDBACK <file_index> <action_string>"
 */
char* handle_review_feedback(const char *command) {
    // We will use a dynamically allocated buffer for the output list
    char *response = (char*)malloc(BUFFER_SIZE * 5); 
    if (response == NULL) return "ERROR: Memory allocation failure.\n";
    response[0] = '\0';

    int file_index;
    char action_str[100];
    
    // Check if the command is for ACTION (Review/Response)
    if (sscanf(command, "REVIEW_FEEDBACK %d %[^\n]", &file_index, action_str) == 2) {
        // --- ACTION (RESPONSE) COMMAND ---
        Feedback feedback;
        
        // 1. Open and Lock the specific Feedback Record
        int feedback_fd = open("./data/feedback.dat", O_RDWR);
        if (feedback_fd == -1) {
            strcpy(response, "ERROR: Cannot open feedback file.\n");
            return response;
        }

        // Lock the specific record using its file index
        if (lock_record(feedback_fd, file_index, sizeof(Feedback), F_WRLCK) != 0) {
            close(feedback_fd);
            strcpy(response, "ERROR: Failed to lock feedback record.\n");
            return response;
        }
        
        // 2. Read the record, update it, and write back
        if (read_record(feedback_fd, &feedback, sizeof(Feedback), file_index) <= 0) {
            lock_record(feedback_fd, file_index, sizeof(Feedback), F_UNLCK);
            close(feedback_fd);
            snprintf(response, 100, "ERROR: Feedback entry %d not found.\n", file_index);
            return response;
        }
        
        // Update fields
        feedback.review_status = 1; // Mark as reviewed
        strncpy(feedback.action_taken, action_str, sizeof(feedback.action_taken) - 1);
        feedback.action_taken[sizeof(feedback.action_taken) - 1] = '\0';
        
        if (update_feedback_record(file_index, &feedback) < 0) {
            lock_record(feedback_fd, file_index, sizeof(Feedback), F_UNLCK);
            close(feedback_fd);
            strcpy(response, "FATAL: Failed to write feedback update.\n");
            return response;
        }

        // 3. Release Lock and Respond
        lock_record(feedback_fd, file_index, sizeof(Feedback), F_UNLCK);
        close(feedback_fd);
        snprintf(response, 256, "SUCCESS: Feedback #%d reviewed and action logged.\n", file_index);
        return response;
    } 
    
    // Check if the command is for VIEW LIST
    else if (strcmp(command, "REVIEW_FEEDBACK") == 0) {
        // --- VIEW LIST COMMAND ---
        int feedback_fd = open("./data/feedback.dat", O_RDONLY);
        if (feedback_fd == -1) {
            strcpy(response, "SUCCESS: No feedback found.\n");
            return response;
        }
        
        lock_record(feedback_fd, 0, 0, F_RDLCK); // Global read lock

        Feedback feedback;
        User customer;
        int record_index = 1;
        int found_count = 0;
        
        strcat(response, "SUCCESS: Customer Feedback List:\n");
        strcat(response, "------------------------------------------------------------------------------------------------\n");
        strcat(response, "| Index | Status   | Cust ID | Customer Name | Message\n");
        strcat(response, "------------------------------------------------------------------------------------------------\n");

        while (read_record(feedback_fd, &feedback, sizeof(Feedback), record_index) > 0) {
            found_count++;
            
            // Get Customer Name
            get_user_by_id(feedback.customer_id, &customer);
            
            char message_clean[40];
            strncpy(message_clean, feedback.message, 39);
            message_clean[39] = '\0'; 

            char temp_line[256];
            snprintf(temp_line, sizeof(temp_line), 
                     "| %-5d | %-8s | %-7d | %-13s | %s\n",
                     record_index,
                     (feedback.review_status == 1 ? "REVIEWED" : "PENDING"),
                     feedback.customer_id,
                     (feedback.customer_id > 0 ? customer.name : "N/A"),
                     message_clean);
            
            if (strlen(response) + strlen(temp_line) >= BUFFER_SIZE * 5) break; 
            strcat(response, temp_line);
            
            record_index++;
        }
        
        lock_record(feedback_fd, 0, 0, F_UNLCK);
        close(feedback_fd);
        
        strcat(response, "------------------------------------------------------------------------------------------------\n");
        return response;
    }
    
    // Default error for malformed command
    strcpy(response, "ERROR: Invalid REVIEW_FEEDBACK command format.\n");
    return response;
}