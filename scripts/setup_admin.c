// File: banking_system/scripts/setup_admin.c (FINAL ADMIN PASSWORD PATCH)

#include "../include/utils.h"

// Helper function to initialize a file
void initialize_file(const char *filepath) {
    int fd = open(filepath, O_CREAT | O_WRONLY | O_TRUNC, 0666);
    if (fd == -1) {
        perror("Error opening/creating file");
        _exit(1);
    }
    printf("Successfully created: %s\n", filepath);
    close(fd);
}

int main() {
    // 1. Create Data Files
    printf("--- Initializing Data Files ---\n");
    initialize_file("./data/users.dat");
    initialize_file("./data/accounts.dat");

    // 2. Create Administrator User
    printf("--- Creating Administrator ---\n");
    User admin;
    admin.user_id = 4001; // Unique ID for Admin
    admin.role = ROLE_ADMINISTRATOR;
    admin.is_logged_in = 0;
    admin.age = 45;
    
    strncpy(admin.name, "Admin", sizeof(admin.name) - 1);
    admin.name[sizeof(admin.name) - 1] = '\0';
    
    // CRITICAL: Set password to 'a'
    strncpy(admin.password, "a", sizeof(admin.password) - 1); 
    admin.password[sizeof(admin.password) - 1] = '\0';
    
    strncpy(admin.address, "HQ", sizeof(admin.address) - 1);
    admin.address[sizeof(admin.address) - 1] = '\0';
    
    // 3. Write Admin Record using System Call
    int user_fd = open("./data/users.dat", O_WRONLY | O_APPEND);
    if (user_fd == -1) {
        perror("Error opening users.dat for append");
        return 1;
    }
    
    ssize_t bytes_written = write(user_fd, &admin, sizeof(User));
    
    if (bytes_written == sizeof(User)) {
        printf("SUCCESS: Administrator (ID: %d) written to users.dat with password 'a'.\n", admin.user_id);
    } else {
        perror("FAILED to write Administrator record");
    }
    
    close(user_fd);
    return 0;
}