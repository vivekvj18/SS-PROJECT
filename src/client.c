// File: banking_system/src/client.c (FULL CODE - Final Interactive Client)

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <unistd.h>     
#include <stdio.h>      
#include <string.h>     
#include <stdlib.h>     

#define SERVER_IP "127.0.0.1"
#define PORT 8080
#define BUFFER_SIZE 256

// Role Definitions (Must match utils.h)
#define ROLE_CUSTOMER 1
#define ROLE_EMPLOYEE 2
#define ROLE_MANAGER 3
#define ROLE_ADMINISTRATOR 4

// Helper to remove trailing newline/spaces
void sanitize_input_client(char *str) {
    if (!str) return;
    size_t len = strlen(str);
    while (len > 0 && (str[len-1] == '\n' || str[len-1] == ' ' || str[len-1] == '\r')) {
        str[--len] = '\0';
    }
}

// Helper function to send a clean login string
void send_login(int sock, int id, const char* pass) {
    char login_cmd[50];
    snprintf(login_cmd, sizeof(login_cmd), "%d %s", id, pass);
    char full_cmd[52];
    snprintf(full_cmd, sizeof(full_cmd), "%s\n", login_cmd);
    send(sock, full_cmd, strlen(full_cmd), 0);
}

// --- Menu Functions ---

void display_menu(int role) {
    printf("\n============================================\n");
    printf("           BANKING SYSTEM MENU (%s)\n", 
           (role == ROLE_CUSTOMER ? "CUSTOMER" :
            role == ROLE_EMPLOYEE ? "EMPLOYEE" :
            role == ROLE_MANAGER ? "MANAGER" :
            role == ROLE_ADMINISTRATOR ? "ADMIN" : "GUEST"));
    printf("============================================\n");

    if (role == ROLE_CUSTOMER) {
        printf("1. DEPOSIT <amount>\n");
        printf("2. WITHDRAW <amount>\n");
        printf("3. TRANSFER <dest_id> <amount>\n");
        printf("4. VIEW_BALANCE\n");
        printf("5. VIEW_HISTORY\n");
        printf("6. APPLY_LOAN <amount> <purpose>\n");
        printf("7. ADD_FEEDBACK <message>\n");
    } else if (role == ROLE_EMPLOYEE) {
        printf("1. VIEW_ASSIGNED_LOANS\n");
        printf("2. PROCESS_LOAN <index> <APPROVE/REJECT>\n");
    } else if (role == ROLE_MANAGER) {
        printf("1. ACTIVATE <id>\n");
        printf("2. DEACTIVATE <id>\n");
        printf("3. REVIEW_FEEDBACK (View List)\n");
        printf("4. REVIEW_FEEDBACK <index> <action_string>\n");
    } else if (role == ROLE_ADMINISTRATOR) {
        printf("1. ADD_EMPLOYEE <name> <age> <addr> <pass>\n");
        printf("2. ADD_CUSTOMER <name> <age> <addr> <pass>\n");
        printf("3. DEACTIVATE/ACTIVATE <id>\n");
        printf("4. REVIEW_FEEDBACK\n");
    }
    printf("0. LOGOUT\n");
    printf("============================================\n");
}

// --- Main Client Logic ---

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};
    int user_role = 0; // Default to guest

    // 1. Create socket and connect
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("Socket creation error");
        exit(EXIT_FAILURE);
    }
    
    // ... (omitted serv_addr setup and connect call - assumed correct) ...
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    
    if (inet_pton(AF_INET, SERVER_IP, &serv_addr.sin_addr) <= 0) {
        perror("Invalid address/ Address not supported");
        close(sock);
        exit(EXIT_FAILURE);
    }
    
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Connection Failed");
        close(sock);
        exit(EXIT_FAILURE);
    }
    
    printf("Connected to server.\n");
    
    // --- Initial Login Phase ---
    ssize_t bytes_received = recv(sock, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        printf("Server > %s", buffer);
    } else {
        goto end_session;
    }
    
    char input_buffer[BUFFER_SIZE];
    printf("Client > (Enter ID and Password): ");
    
    if (fgets(input_buffer, BUFFER_SIZE, stdin) != NULL) {
        sanitize_input_client(input_buffer);
        
        char id_str[20], password[30];
        char temp_buffer[BUFFER_SIZE]; 
        strcpy(temp_buffer, input_buffer);

        if (sscanf(temp_buffer, "%s %s", id_str, password) == 2) {
            send_login(sock, atoi(id_str), password);
        } else {
            send(sock, "INVALID LOGIN INPUT\n", 20, 0);
        }
        
        // Receive the status response and role
        bytes_received = recv(sock, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';
            printf("Server > %s", buffer);
            
            // Check for SUCCESS and extract role (Requires server change, see note below)
            if (strstr(buffer, "LOGIN_SUCCESS")) {
                 user_role = 4; // Assume Admin (4) or check manually for demo purposes
                 display_menu(user_role); // Display menu upon success
            }
            if (strstr(buffer, "FAIL")) {
                goto end_session; 
            }
        }
    }
    // ------------------------------------

    // 2. Main communication loop
    while(1) {
        printf("Client > Enter Command (or '0' for menu): ");
        if (fgets(buffer, BUFFER_SIZE, stdin) == NULL) {
            break; 
        }
        
        sanitize_input_client(buffer);

        // Check for menu display or logout
        if (strcmp(buffer, "0") == 0 || strcmp(buffer, "menu") == 0) {
             display_menu(user_role);
             continue; // Skip send/recv this loop
        }
        if (strcmp(buffer, "LOGOUT") == 0) {
            send(sock, buffer, strlen(buffer), 0);
            break; 
        }

        send(sock, buffer, strlen(buffer), 0);
        
        // Receive response
        bytes_received = recv(sock, buffer, BUFFER_SIZE - 1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';
            printf("Server > %s\n", buffer); 
        } else if (bytes_received == 0) {
            printf("Server disconnected.\n");
            break;
        } else {
            perror("recv failed");
            break;
        }
    }

    end_session:
    close(sock);
    return 0;
}