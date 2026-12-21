#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
using namespace std;

int main()
{
    // 1. Create socket
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        perror("socket");
        return 1;
    }

    // Allow rebinding the port even if it's in TIME_WAIT from a previous run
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

    // 5. Accept loop — serve clients one at a time, forever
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
            continue;   // don't kill the server over one failed accept
        }

        std::cout << "Client connected\n";

        // 6. Read one message from this client
        char buffer[1024];
        ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        cout<<"n : "<<n<<endl;
        if (n > 0)
        {
            buffer[n] = '\0';
            std::cout << "Client said: " << buffer << "\n";

            const char *reply = "Got it\n";
            send(client_fd, reply, strlen(reply), 0);
        }
        else if (n == 0)
        {
            std::cout << "Client disconnected\n";
        }
        else
        {
            perror("recv");
        }

        // 7. Close only this client's socket; keep listening for the next one
        close(client_fd);
    }

    // Unreachable, but good practice
    close(socket_fd);
    return 0;
}