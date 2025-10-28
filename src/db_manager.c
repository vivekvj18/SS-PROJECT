// File: banking_system/src/db_manager.c (FULL CODE - Phase 5, Step 2 DB Fix)

#include "../include/utils.h"

// --- Low-Level File Utilities (Unchanged) ---
int get_record_count(int fd, size_t record_size) {
    off_t current_pos = lseek(fd, 0, SEEK_CUR);
    off_t file_size = lseek(fd, 0, SEEK_END);
    lseek(fd, current_pos, SEEK_SET); 
    if (file_size == -1 || record_size == 0) return 0;
    return (int)(file_size / record_size);
}
ssize_t read_record(int fd, void *buffer, size_t size, int record_index) {
    off_t offset = (off_t)(record_index - 1) * size;
    if (lseek(fd, offset, SEEK_SET) == -1) return -1;
    ssize_t bytes_read = read(fd, buffer, size);
    if (bytes_read == -1) return -1;
    if (bytes_read != size) return 0; 
    return bytes_read;
}
ssize_t write_record(int fd, void *data, size_t size, int record_index) {
    off_t offset = (off_t)(record_index - 1) * size;
    if (lseek(fd, offset, SEEK_SET) == -1) return -1;
    ssize_t bytes_written = write(fd, data, size);
    if (bytes_written == -1) return -1;
    if (bytes_written != size) return 0; 
    return bytes_written;
}
ssize_t append_record(int fd, void *data, size_t size) {
    if (lseek(fd, 0, SEEK_END) == -1) return -1;
    ssize_t bytes_written = write(fd, data, size);
    if (bytes_written == -1) return -1;
    if (bytes_written != size) return 0;
    return bytes_written;
}

// --- Synchronization Utilities (Unchanged) ---
int lock_record(int fd, int record_index, size_t size, short type) {
    struct flock lock;
    lock.l_type = type;            
    lock.l_whence = SEEK_SET;      
    lock.l_start = (off_t)(record_index - 1) * size; 
    lock.l_len = size;             
    if (fcntl(fd, F_SETLKW, &lock) == -1) return -1;
    return 0;
}

extern void print_raw_bytes(const char *label, const char *data); 


// --- Authentication/Session Logic (Unchanged) ---

int authenticate_user(int user_id, const char *password) {
    int user_fd = open("./data/users.dat", O_RDWR); 
    if (user_fd == -1) return -1;
    User user;
    int record_index = 1;

    while (read_record(user_fd, &user, sizeof(User), record_index) > 0) {
        if (user.user_id == user_id) {
            
            user.password[sizeof(user.password) - 1] = '\0';
            
            size_t disk_pass_len = strlen(user.password);
            
            int cmp_result = 1; 
            if (disk_pass_len == strlen(password)) {
                 cmp_result = strncmp(user.password, password, disk_pass_len);
            }
            
            if (cmp_result != 0) { close(user_fd); return -1; } 
            
            if (user.role == ROLE_CUSTOMER) {
                int account_status = get_account_by_id_and_lock(user_id, NULL, F_RDLCK);
                if (account_status == -3) { close(user_fd); return -3; } 
                if (account_status <= 0) { close(user_fd); return -1; } 
                get_account_by_id_and_lock(user_id, NULL, F_UNLCK); 
            }
            
            if (lock_record(user_fd, record_index, sizeof(User), F_WRLCK) != 0) { close(user_fd); return -1; } 
            
            read_record(user_fd, &user, sizeof(User), record_index);
            
            if (user.is_logged_in == 1) { 
                lock_record(user_fd, record_index, sizeof(User), F_UNLCK); 
                close(user_fd); 
                return -2;
            }
            
            user.is_logged_in = 1;
            write_record(user_fd, &user, sizeof(User), record_index);
            
            close(user_fd);
            return record_index; 
        }
        record_index++;
    }
    close(user_fd);
    return -1; 
}


// --- User/Staff Utilities (Updated: get_user_by_id added) ---

int get_user_by_index(int index, User *user) {
    int user_fd = open("./data/users.dat", O_RDONLY);
    if (user_fd == -1) return -1;
    ssize_t status = read_record(user_fd, user, sizeof(User), index);
    close(user_fd);
    return (status > 0) ? 0 : -1;
}

/* * Helper to find a specific user by ID (for printing name/details in reports)
 * Returns: 0 on success, -1 on failure.
 */
int get_user_by_id(int user_id, User *user) {
    int user_fd = open("./data/users.dat", O_RDONLY);
    if (user_fd == -1) return -1;

    User current_user;
    int record_index = 1;
    int status = -1;

    while (read_record(user_fd, &current_user, sizeof(User), record_index) > 0) {
        if (current_user.user_id == user_id) {
            memcpy(user, &current_user, sizeof(User));
            status = 0;
            break;
        }
        record_index++;
    }
    close(user_fd);
    return status;
}

int add_user(int role, const char *name, int age, const char *address, const char *password) {
    int user_fd = open("./data/users.dat", O_WRONLY | O_APPEND);
    if (user_fd == -1) return -1;
    lock_record(user_fd, 0, 0, F_WRLCK); 
    int count = get_record_count(user_fd, sizeof(User));
    int new_id = (role == ROLE_CUSTOMER) ? 1000 + count + 1 : 2000 + count + 1; 

    User user;
    user.user_id = new_id;
    user.role = role;
    user.age = age;
    user.is_logged_in = 0;
    
    strncpy(user.name, name, sizeof(user.name) - 1); user.name[sizeof(user.name) - 1] = '\0';
    strncpy(user.address, address, sizeof(user.address) - 1); user.address[sizeof(user.address) - 1] = '\0';
    strncpy(user.password, password, sizeof(user.password) - 1); user.password[sizeof(user.password) - 1] = '\0'; 

    if (append_record(user_fd, &user, sizeof(User)) <= 0) {
        lock_record(user_fd, 0, 0, F_UNLCK);
        close(user_fd);
        return -1;
    }
    lock_record(user_fd, 0, 0, F_UNLCK);
    close(user_fd);
    return new_id;
}

int add_account(int customer_id) {
    int account_fd = open("./data/accounts.dat", O_WRONLY | O_APPEND);
    if (account_fd == -1) return -1;
    lock_record(account_fd, 0, 0, F_WRLCK); 

    Account account;
    account.account_id = customer_id;
    account.balance = 0.0;
    account.is_active = 1; 

    if (append_record(account_fd, &account, sizeof(Account)) <= 0) {
        lock_record(account_fd, 0, 0, F_UNLCK);
        close(account_fd);
        return -1;
    }
    lock_record(account_fd, 0, 0, F_UNLCK);
    close(account_fd);
    return 0;
}

// --- Loan/Account Management ---
int get_account_by_id_and_lock(int account_id, Account *account, short lock_type) {
    int account_fd = open("./data/accounts.dat", O_RDWR);
    if (account_fd == -1) return -1;
    
    Account current_account;
    int record_index = 1;

    while (read_record(account_fd, &current_account, sizeof(Account), record_index) > 0) {
        if (current_account.account_id == account_id) {
            
            if (lock_type != 0) { if (lock_record(account_fd, record_index, sizeof(Account), lock_type) != 0) { close(account_fd); return -1; } }
            
            if (current_account.is_active == 0) {
                if (lock_type != 0) { lock_record(account_fd, record_index, sizeof(Account), F_UNLCK); }
                close(account_fd);
                return -3;
            }

            if (account != NULL) { read_record(account_fd, &current_account, sizeof(Account), record_index); memcpy(account, &current_account, sizeof(Account)); }
            
            close(account_fd);
            if (lock_type == F_UNLCK) return record_index; 

            return record_index; 
        }
        record_index++;
    }
    close(account_fd);
    return 0;
}
int update_account_record(int account_id, const Account *account) {
    int account_fd = open("./data/accounts.dat", O_RDWR);
    if (account_fd == -1) return -1;
    
    Account temp_account;
    int record_index = 1;
    int status = -1;
    while (read_record(account_fd, &temp_account, sizeof(Account), record_index) > 0) {
        if (temp_account.account_id == account_id) {
            // NOTE: The caller must hold the lock!
            if (write_record(account_fd, (void*)account, sizeof(Account), record_index) > 0) { status = 0; }
            break;
        }
        record_index++;
    }
    close(account_fd);
    return status;
}

// --- PHASE 5, STEP 2: Loan/Feedback Update Functions (NEW/MODIFIED) ---

/* * Finds loan by file index, copies data to 'loan', and applies/releases lock.
 * Returns: 1 on success, 0 if not found, -1 on failure.
 */
int get_loan_by_index_and_lock(int index, Loan *loan, short lock_type) {
    int loan_fd = open("./data/loans.dat", O_RDWR);
    if (loan_fd == -1) return -1;
    
    // 1. Acquire Lock (only for write/unlcok requests, read only is fine without)
    if (lock_type != 0 && lock_record(loan_fd, index, sizeof(Loan), lock_type) != 0) {
        close(loan_fd);
        return -1;
    }

    // 2. Read the record
    ssize_t status = read_record(loan_fd, loan, sizeof(Loan), index);
    
    // 3. Release lock if requested
    if (lock_type == F_UNLCK) {
        lock_record(loan_fd, index, sizeof(Loan), F_UNLCK);
    }
    
    close(loan_fd);
    return (status > 0) ? 1 : 0;
}

/* * Updates an existing loan record. (Assumes lock is held by caller)
 * Returns: 0 on success, -1 on failure.
 */
int update_loan_record(int loan_file_index, const Loan *loan) {
    int loan_fd = open("./data/loans.dat", O_RDWR);
    if (loan_fd == -1) return -1;
    
    // NOTE: The caller must have already acquired the lock on this index!
    int status = (write_record(loan_fd, (void*)loan, sizeof(Loan), loan_file_index) > 0) ? 0 : -1;
    
    close(loan_fd);
    return status;
}

/* * Updates an existing feedback record. (Assumes lock is held by caller)
 * Returns: 0 on success, -1 on failure.
 */
int update_feedback_record(int file_index, const Feedback *feedback) {
    int feedback_fd = open("./data/feedback.dat", O_RDWR);
    if (feedback_fd == -1) return -1;
    
    // NOTE: The caller must have already acquired the lock on this index!
    int status = (write_record(feedback_fd, (void*)feedback, sizeof(Feedback), file_index) > 0) ? 0 : -1;
    
    close(feedback_fd);
    return status;
}


/* * Executes an atomic update of customer balance and logs the loan disbursement.
 * Returns: 0 on success, -1 on failure.
 */
int update_account_and_log_disbursal(int customer_id, double amount) {
    Account account;
    // 1. Acquire EXCLUSIVE LOCK on the customer account (Blocking call)
    int account_index = get_account_by_id_and_lock(customer_id, &account, F_WRLCK);

    if (account_index <= 0) {
        return -1; // Account not found or inactive.
    }
    
    // --- CRITICAL SECTION START ---
    
    // 2. Disburse funds
    account.balance += amount;
    
    // 3. Update the Account record (Lock is held)
    if (update_account_record(customer_id, &account) < 0) {
        get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
        return -1;
    }
    
    // 4. Log the transaction (Lock is held)
    if (add_transaction_record(customer_id, TXN_LOAN_DISBURSAL, amount) < 0) {
         // NOTE: A real system would require compensation/rollback logic here.
         get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
         return -1;
    }

    // --- CRITICAL SECTION END ---
    
    // 5. Release the Lock
    get_account_by_id_and_lock(customer_id, NULL, F_UNLCK);
    
    return 0;
}


int add_transaction_record(int account_id, int type, double amount) {
    int txn_fd = open("./data/transactions.dat", O_WRONLY | O_APPEND | O_CREAT, 0666);
    if (txn_fd == -1) return -1;
    lock_record(txn_fd, 0, 0, F_WRLCK); 
    Transaction txn;
    txn.account_id = account_id;
    txn.type = type;
    txn.amount = amount;
    // NOTE: time() is required for proper logging
    time(&txn.timestamp); 
    
    if (append_record(txn_fd, &txn, sizeof(Transaction)) <= 0) { lock_record(txn_fd, 0, 0, F_UNLCK); close(txn_fd); return -1; }
    lock_record(txn_fd, 0, 0, F_UNLCK);
    close(txn_fd);
    return 0;
}

int add_loan_application(int customer_id, double amount, const char *purpose) {
    int loan_fd = open("./data/loans.dat", O_WRONLY | O_APPEND | O_CREAT, 0666);
    if (loan_fd == -1) return -1;
    
    lock_record(loan_fd, 0, 0, F_WRLCK); 

    Loan loan;
    loan.customer_id = customer_id;
    loan.amount = amount;
    loan.status = LOAN_STATUS_PENDING; 
    loan.assigned_to_employee_id = 0; 
    strncpy(loan.purpose, purpose, sizeof(loan.purpose) - 1);
    loan.purpose[sizeof(loan.purpose) - 1] = '\0';
    time(&loan.application_time); 

    if (append_record(loan_fd, &loan, sizeof(Loan)) <= 0) {
        lock_record(loan_fd, 0, 0, F_UNLCK);
        close(loan_fd);
        return -1;
    }

    lock_record(loan_fd, 0, 0, F_UNLCK);
    close(loan_fd);
    return 1;
}

int add_feedback_entry(int customer_id, const char *message) {
    int feedback_fd = open("./data/feedback.dat", O_WRONLY | O_APPEND | O_CREAT, 0666);
    if (feedback_fd == -1) return -1;
    
    lock_record(feedback_fd, 0, 0, F_WRLCK); 

    Feedback feedback;
    feedback.customer_id = customer_id;
    feedback.review_status = 0; 
    strncpy(feedback.message, message, sizeof(feedback.message) - 1);
    feedback.message[sizeof(feedback.message) - 1] = '\0';
    feedback.action_taken[0] = '\0'; 

    if (append_record(feedback_fd, &feedback, sizeof(Feedback)) <= 0) {
        lock_record(feedback_fd, 0, 0, F_UNLCK);
        close(feedback_fd);
        return -1;
    }

    lock_record(feedback_fd, 0, 0, F_UNLCK);
    close(feedback_fd);
    return 1;
}