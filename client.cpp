#include <iostream>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
using namespace std;

int main(){
    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0){
        perror("socket");
        return -1;
    }

    // Build server address
    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

    // Connect to server
    if (connect(client_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0){
        perror("connect");
        close(client_socket);
        return -1;
    }

    char message[1024];
    char buffer[1024];

    while (true){
        cout << "You: ";
        if (!cin.getline(message, sizeof(message))){
            break;                          // Ctrl+D or input error
        }

        if (strcmp(message, "exit") == 0){
            break;                          // don't send "exit" to the server
        }

        ssize_t sent = send(client_socket, message, strlen(message), 0);
        if (sent < 0){
            perror("send");
            break;
        }

        ssize_t n = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (n > 0){
            buffer[n] = '\0';
            cout << "Server replied: " << buffer << '\n';
        }
        else if (n == 0){
            cout << "Server closed connection\n";
            break;
        }
        else{
            perror("recv");
            break;
        }
    }

    close(client_socket);
    return 0;
}