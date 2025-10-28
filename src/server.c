// File: banking_system/src/server.c (FULL CODE - Final Employee Integration)

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <unistd.h>     
#include <string.h>     
#include <ctype.h>      
#include "../include/utils.h"

// --- Function Prototypes from other modules ---
extern char* handle_add_customer(const char *command);
extern char* handle_add_employee(const char *command); 
extern char* handle_account_status_change(const char *command);
extern char* handle_deposit_withdraw(int customer_id, const char *command);
extern char* handle_view_balance(int customer_id);
extern char* handle_transfer_funds(int source_id, const char *command); 
extern char* handle_view_history(int customer_id);
extern char* handle_apply_loan(int customer_id, const char *command);
extern char* handle_add_feedback(int customer_id, const char *command);
extern char* handle_review_feedback(const char *command);
extern char* handle_view_assigned_loans(int employee_id); // NEW
extern char* handle_process_loan(int employee_id, const char *command); // NEW
// ---------------------------------------------

#ifndef SO_REUSEPORT
#define SO_REUSEPORT 15
#endif

#define PORT 8080
#define BACKLOG 10
#define BUFFER_SIZE 256

// Helper function definitions 
void sanitize_input(char *str) {
    if (str == NULL) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len-1] == '\n' || str[len-1] == ' ' || str[len-1] == '\r')) {
        str[--len] = '\0';
    }
}
extern int authenticate_user(int user_id, const char *password);
extern int get_user_by_index(int index, User *user);
extern ssize_t read_record(int fd, void *buffer, size_t size, int record_index);
extern ssize_t write_record(int fd, void *data, size_t size, int record_index);
extern int lock_record(int fd, int record_index, size_t size, short type);


void handle_client(int client_socket) {
    char buffer[BUFFER_SIZE];
    ssize_t bytes_received;
    
    int logged_in_user_index = -1;
    int user_fd = -1; 
    
    char user_id_str[20]; 
    char password[30];    
    int user_id = 0; 
    
    User current_user; 

    setbuf(stdout, NULL); 

    // --- LOGIN PHASE ---
    send(client_socket, "LOGIN: Enter USER_ID and PASSWORD (e.g., 4001 adminpass):\n", 60, 0);
    
    bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_received <= 0) goto end_session;
    buffer[bytes_received] = '\0';
    
    sanitize_input(buffer);

    if (sscanf(buffer, "%s %s", user_id_str, password) != 2) {
        send(client_socket, "STATUS: LOGIN_FAIL_CREDENTIALS (Malformed input)\n", 50, 0);
        goto end_session;
    }
    user_id = atoi(user_id_str);

    logged_in_user_index = authenticate_user(user_id, password);
    
    // Check login status
    if (logged_in_user_index > 0) {
        if (get_user_by_index(logged_in_user_index, &current_user) != 0) {
             send(client_socket, "ERROR: Internal user data retrieval failure.\n", 45, 0);
             goto end_session;
        }

        user_fd = open("./data/users.dat", O_RDWR);
        send(client_socket, "STATUS: LOGIN_SUCCESS\n", 23, 0);
    } 
    else if (logged_in_user_index == -3) {
        send(client_socket, "STATUS: LOGIN_FAIL_ACCOUNT_INACTIVE\n", 37, 0);
        goto end_session;
    }
    else if (logged_in_user_index == -2) {
        send(client_socket, "STATUS: LOGIN_FAIL_ALREADY_LOGGED_IN\n", 38, 0);
        goto end_session;
    } else {
        send(client_socket, "STATUS: LOGIN_FAIL_CREDENTIALS\n", 32, 0);
        goto end_session;
    }
    
    // --- MAIN SESSION LOOP ---
    
    while ((bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0)) > 0) {
        buffer[bytes_received] = '\0';
        
        char command[BUFFER_SIZE];
        for (int i = 0; i < bytes_received && i < BUFFER_SIZE; i++) {
            command[i] = toupper(buffer[i]);
        }
        command[bytes_received] = '\0';
        
        const char *response = NULL;
        
        if (strncmp(command, "LOGOUT", 6) == 0 || strncmp(command, "EXIT", 4) == 0) {
            break;
        } 
        
        // --- ADMIN COMMANDS ---
        else if (current_user.role == ROLE_ADMINISTRATOR) {
            if (strncmp(command, "ADD_CUSTOMER", 12) == 0) {
                response = handle_add_customer(buffer); 
            } 
            else if (strncmp(command, "ADD_EMPLOYEE", 12) == 0) {
                 response = handle_add_employee(buffer);
            }
            else if (strncmp(command, "ACTIVATE", 8) == 0 || strncmp(command, "DEACTIVATE", 10) == 0) {
                response = handle_account_status_change(buffer);
            }
            else if (strncmp(command, "REVIEW_FEEDBACK", 15) == 0) {
                 response = handle_review_feedback(buffer);
            }
            else {
                response = "ERROR: Admin command not recognized.\n";
            }
        }
        
        // --- MANAGER COMMANDS ---
        else if (current_user.role == ROLE_MANAGER) {
            if (strncmp(command, "ACTIVATE", 8) == 0 || strncmp(command, "DEACTIVATE", 10) == 0) {
                response = handle_account_status_change(buffer);
            }
            else if (strncmp(command, "REVIEW_FEEDBACK", 15) == 0) {
                 response = handle_review_feedback(buffer);
            }
            else {
                response = "ERROR: Manager command not recognized.\n";
            }
        }

        // --- EMPLOYEE COMMANDS (NEW) ---
        else if (current_user.role == ROLE_EMPLOYEE) {
            if (strncmp(command, "VIEW_ASSIGNED_LOANS", 19) == 0) {
                response = handle_view_assigned_loans(current_user.user_id);
            }
            else if (strncmp(command, "PROCESS_LOAN", 12) == 0) {
                response = handle_process_loan(current_user.user_id, buffer);
            }
            else {
                response = "ERROR: Employee command not recognized.\n";
            }
        }

        // --- CUSTOMER COMMANDS ---
        else if (current_user.role == ROLE_CUSTOMER) {
            if (strncmp(command, "DEPOSIT", 7) == 0 || strncmp(command, "WITHDRAW", 8) == 0) {
                response = handle_deposit_withdraw(current_user.user_id, command);
            } 
            else if (strncmp(command, "TRANSFER", 8) == 0) {
                 response = handle_transfer_funds(current_user.user_id, command);
            }
            else if (strncmp(command, "VIEW_BALANCE", 12) == 0) {
                 response = handle_view_balance(current_user.user_id);
            }
            else if (strncmp(command, "VIEW_HISTORY", 12) == 0) {
                 response = handle_view_history(current_user.user_id);
            }
            else if (strncmp(command, "APPLY_LOAN", 10) == 0) {
                 response = handle_apply_loan(current_user.user_id, buffer); 
            }
            else if (strncmp(command, "ADD_FEEDBACK", 12) == 0) {
                 response = handle_add_feedback(current_user.user_id, buffer); 
            }
            else {
                 response = "ERROR: Customer command not recognized.\n";
            }
        }
        
        // --- DEFAULT RESPONSE ---
        else {
             response = "Session active. Command not recognized or access denied.\n";
        }
        
        send(client_socket, response, strlen(response), 0);
    }

    end_session:
    // ... (Logout logic remains the same) ...
    if (logged_in_user_index > 0) {
        User user;
        if (get_user_by_index(logged_in_user_index, &user) == 0) { 
            user.is_logged_in = 0; 
            int fd = open("./data/users.dat", O_RDWR);
            if(fd != -1) {
                write_record(fd, &user, sizeof(User), logged_in_user_index);
                lock_record(fd, logged_in_user_index, sizeof(User), F_UNLCK);
                close(fd);
            }
        }
    }

    close(client_socket);
    exit(0);
}


int main() {
    setbuf(stdout, NULL); // CRITICAL: Force the output buffer to flush immediately!

    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    pid_t child_pid;
    
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }
    
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))) {
        perror("setsockopt failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY; 
    address.sin_port = htons(PORT);
    
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }
    
    if (listen(server_fd, BACKLOG) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    // Print success message after listen()
    printf("Server listening on port %d...\n", PORT);

    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept failed");
            continue;
        }

        if ((child_pid = fork()) < 0) {
            perror("fork failed");
            close(new_socket);
            continue;
        }

        if (child_pid == 0) {
            close(server_fd); 
            handle_client(new_socket); 
        } else {
            close(new_socket); 
            waitpid(-1, NULL, WNOHANG); 
        }
    }
    
    close(server_fd);
    return 0;
}