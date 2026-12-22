#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <csignal>
#include <cstring>
using namespace std;

int main()
{
    // Auto-reap children so they don't become zombies
    signal(SIGCHLD, SIG_IGN);

    // 1. Create socket
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        perror("socket");
        return 1;
    }

    // Allow rebinding the port even if it's in TIME_WAIT
    int opt = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 2. Build address
    sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);

    // 3. Bind
    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        perror("bind");
        close(socket_fd);
        return 1;
    }

    // 4. Listen
    if (listen(socket_fd, 5) < 0)
    {
        perror("listen");
        close(socket_fd);
        return 1;
    }

    std::cout << "Server listening on 127.0.0.1:8080\n";

    // 5. Accept loop — fork a child per client
    while (true)
    {
        sockaddr_in client_address;
        socklen_t client_len = sizeof(client_address);

        int client_fd = accept(socket_fd,
                               (struct sockaddr *)&client_address,
                               &client_len);
        if (client_fd < 0)
        {
            perror("accept");
            continue;
        }

        std::cout << "Client connected\n";

        pid_t pid = fork();
        if (pid < 0)
        {
            perror("fork");
            close(client_fd);
            continue;
        }
        else if (pid == 0)
        {
            // ---- CHILD ----
            close(socket_fd);   // child doesn't need the listening socket
            cout<<"PID in Child : "<< pid <<endl;
            char buffer[1024];
            while (true)
            {
                ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
                if (n > 0)
                {
                    buffer[n] = '\0';
                    std::cout << "[child " << getpid()
                              << "] Client said: " << buffer << "\n";

                    const char *reply = "Got it\n";
                    send(client_fd, reply, strlen(reply), 0);
                }
                else if (n == 0)
                {
                    std::cout << "[child " << getpid()
                              << "] Client disconnected\n";
                    break;
                }
                else
                {
                    perror("recv");
                    break;
                }
            }

            close(client_fd);
            _exit(0);           // child exits here, never returns to accept loop
        }
        else
        {
            // ---- PARENT ----
            cout<<"PID in parent : "<< pid <<endl;
            cout<<"process id in parent : "<< getpid() << endl;
            close(client_fd);   // parent doesn't use this client's socket
            // SIGCHLD=SIG_IGN handles reaping; no waitpid needed
        }
    }

    close(socket_fd);
    return 0;
}