#include <iostream>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
using namespace std;

int main(int argc, char *argv[])
{
    bool once = false;
    int hold_seconds = 5;
    const char *once_message = "hello from stress\n";

    // ---- parse flags ----
    for (int i = 1; i < argc; i++)  
    {
        string arg = argv[i];
        if (arg == "--once")
        {
            once = true;
        }
        else if (arg == "--hold" && i + 1 < argc)
        {
            hold_seconds = atoi(argv[++i]);
        }
        else if (arg == "--msg" && i + 1 < argc)
        {
            once_message = argv[++i];
        }
        else
        {
            cerr << "Unknown argument: " << arg << "\n";
            cerr << "Usage: " << argv[0]
                 << " [--once] [--hold <seconds>] [--msg <text>]\n";
            return 1;
        }
    }

    // 1. Create socket
    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0)
    {
        perror("socket");
        return 1;
    }

    // 2. Build server address
    sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

    // 3. Connect
    if (connect(client_socket, (struct sockaddr *)&server_addr,
                sizeof(server_addr)) < 0)
    {
        perror("connect");
        close(client_socket);
        return 1;
    }

    // ---- non-interactive mode ----
    if (once)
    {
        ssize_t sent = send(client_socket, once_message, strlen(once_message), 0);
        if (sent < 0)
        {
            perror("send");
            close(client_socket);
            return 1;
        }

        char buffer[1024];
        ssize_t n = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (n > 0)
        {
            buffer[n] = '\0';
            cout << "Server replied: " << buffer;
        }

        // Hold the connection open so the server keeps its worker busy
        sleep(hold_seconds);

        close(client_socket);
        return 0;
    }

    // ---- interactive mode (default) ----
    char message[1024];
    char buffer[1024];

    while (true)
    {
        cout << "You: ";
        if (!cin.getline(message, sizeof(message)))
        {
            break;
        }

        if (strcmp(message, "exit") == 0)
        {
            break;
        }

        ssize_t sent = send(client_socket, message, strlen(message), 0);
        if (sent < 0)
        {
            perror("send");
            break;
        }

        ssize_t n = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        if (n > 0)
        {
            buffer[n] = '\0';
            cout << "Server replied: " << buffer << '\n';
        }
        else if (n == 0)
        {
            cout << "Server closed connection\n";
            break;
        }
        else
        {
            perror("recv");
            break;
        }
    }

    close(client_socket);
    return 0;
}