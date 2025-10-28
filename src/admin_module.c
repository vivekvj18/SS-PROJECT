// File: banking_system/src/admin_module.c (FULL CODE - Phase 4, Step 3)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/utils.h"

// --- Function Prototypes from db_manager.c ---
extern int add_user(int role, const char *name, int age, const char *address, const char *password);
extern int add_account(int customer_id);

/* * Handles the creation of a new customer account.
 * Expected Command Format: "ADD_CUSTOMER Name Age Address Password"
 * Returns: A message string indicating success or failure.
 */
char* handle_add_customer(const char *command) {
    static char response[256];
    char name[50], address[100], password[20];
    int age;
    
    // Simple parsing (skip first token, "ADD_CUSTOMER")
    if (sscanf(command, "ADD_CUSTOMER %s %d %s %s", name, &age, address, password) != 4) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format. Use: ADD_CUSTOMER Name Age Address Password\n");
        return response;
    }
    
    // Critical fix: Ensure null termination
    password[sizeof(password) - 1] = '\0';
    
    if (age <= 0 || age >= 120) {
        snprintf(response, sizeof(response), "ERROR: Invalid age.\n");
        return response;
    }

    int new_customer_id = add_user(ROLE_CUSTOMER, name, age, address, password);

    if (new_customer_id < 0) {
        snprintf(response, sizeof(response), "ERROR: Failed to create new user record.\n");
        return response;
    }

    if (add_account(new_customer_id) < 0) {
        snprintf(response, sizeof(response), "WARNING: User created (ID: %d), but account creation failed.\n", new_customer_id);
        return response;
    }

    snprintf(response, sizeof(response), "SUCCESS: Customer created. ID: %d, Initial Balance: 0.00\n", new_customer_id);
    return response;
}

/* * Handles the creation of a new bank employee account.
 * Expected Command Format: "ADD_EMPLOYEE Name Age Address Password"
 * Returns: A message string indicating success or failure.
 */
char* handle_add_employee(const char *command) {
    static char response[256];
    char name[50], address[100], password[20];
    int age;
    
    // Simple parsing (skip first token, "ADD_EMPLOYEE")
    if (sscanf(command, "ADD_EMPLOYEE %s %d %s %s", name, &age, address, password) != 4) {
        snprintf(response, sizeof(response), "ERROR: Invalid command format. Use: ADD_EMPLOYEE Name Age Address Password\n");
        return response;
    }
    
    // Critical fix: Ensure null termination
    password[sizeof(password) - 1] = '\0';

    if (age <= 18 || age >= 100) {
        snprintf(response, sizeof(response), "ERROR: Invalid employee age.\n");
        return response;
    }

    // Use add_user with ROLE_EMPLOYEE
    int new_employee_id = add_user(ROLE_EMPLOYEE, name, age, address, password);

    if (new_employee_id < 0) {
        snprintf(response, sizeof(response), "ERROR: Failed to create new employee record.\n");
        return response;
    }

    snprintf(response, sizeof(response), "SUCCESS: Employee created. ID: %d\n", new_employee_id);
    return response;
}