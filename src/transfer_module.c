// File: banking_system/src/transfer_module.c (NEW FILE)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../include/utils.h"

// --- Function Prototypes from db_manager.c ---
extern int get_account_by_id_and_lock(int account_id, Account *account, short lock_type);
extern int update_account_record(int account_id, const Account *account);
extern int add_transaction_record(int account_id, int type, double amount);

// Helper function to release locks on both accounts
void release_transfer_locks(int source_id, int destination_id) {
    // Attempt to release the lock on the source account
    get_account_by_id_and_lock(source_id, NULL, F_UNLCK);
    // Attempt to release the lock on the destination account
    get_account_by_id_and_lock(destination_id, NULL, F_UNLCK);
}

/* * Handles the Transfer Funds operation using Two-Phase Locking (2PL).
 * Command Format: "TRANSFER <destination_id> <amount>"
 * Returns: A message string indicating success or failure.
 */
char* handle_transfer_funds(int source_id, const char *command) {
    static char response[256];
    int destination_id;
    double amount;
    
    // Parse the command
    if (sscanf(command, "TRANSFER %d %lf", &destination_id, &amount) != 2 || amount <= 0) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format or amount.\n");
        return response;
    }
    
    if (source_id == destination_id) {
        snprintf(response, sizeof(response), "ERROR: Cannot transfer funds to the same account.\n");
        return response;
    }

    Account source_account;
    Account dest_account;
    int lock_status = -1;

    // --- PHASE 1: LOCK ACQUISITION (Growing Phase) ---
    // IMPORTANT: To prevent deadlocks, always lock resources in a consistent order.
    // We will lock the account with the smaller ID first.

    int id1 = (source_id < destination_id) ? source_id : destination_id;
    int id2 = (source_id < destination_id) ? destination_id : source_id;
    
    int source_is_id1 = (source_id == id1);

    // 1. Lock Account 1 (Smallest ID)
    int lock1_status = get_account_by_id_and_lock(id1, (source_is_id1 ? &source_account : &dest_account), F_WRLCK);
    if (lock1_status <= 0) {
        snprintf(response, sizeof(response), "ERROR: Failed to lock/retrieve account %d.\n", id1);
        return response;
    }

    // 2. Lock Account 2 (Largest ID)
    int lock2_status = get_account_by_id_and_lock(id2, (source_is_id1 ? &dest_account : &source_account), F_WRLCK);
    if (lock2_status <= 0) {
        // Must release the first lock if the second fails
        get_account_by_id_and_lock(id1, NULL, F_UNLCK);
        snprintf(response, sizeof(response), "ERROR: Failed to lock/retrieve account %d.\n", id2);
        return response;
    }

    // --- PHASE 2: EXECUTION (Both locks are held) ---
    // Source and Dest accounts are now locked and contain current data.

    // 3. Check source balance
    if (source_account.balance < amount) {
        release_transfer_locks(source_id, destination_id);
        snprintf(response, sizeof(response), "ERROR: Insufficient balance (%.2f) to transfer %.2f.\n", source_account.balance, amount);
        return response;
    }
    
    // 4. Perform transaction
    source_account.balance -= amount;
    dest_account.balance += amount;

    // 5. Update both account records
    if (update_account_record(source_id, &source_account) < 0 || 
        update_account_record(destination_id, &dest_account) < 0) {
        
        // NOTE: A real system would now perform a rollback (compensatory transaction)
        release_transfer_locks(source_id, destination_id);
        snprintf(response, sizeof(response), "FATAL ERROR: Data update failed. Contact Admin.\n");
        return response;
    }

    // 6. Log transactions
    add_transaction_record(source_id, TXN_TRANSFER_OUT, amount);
    add_transaction_record(destination_id, TXN_TRANSFER_IN, amount);

    // --- PHASE 3: LOCK RELEASE (Shrinking Phase) ---
    release_transfer_locks(source_id, destination_id);

    snprintf(response, sizeof(response), "SUCCESS: Transferred %.2f to %d. New Balance: %.2f.\n", 
             amount, destination_id, source_account.balance);
    return response;
}