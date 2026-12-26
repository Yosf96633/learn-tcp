#include <iostream>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
#include <cctype>
#include <string>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <atomic>
#include <unordered_map>

using namespace std;

// Shared queue of accepted client file descriptors
queue<int> client_queue;
mutex queue_mutex;
condition_variable queue_cv;

// Set to false on shutdown (used to wake up all workers)
atomic<bool> running{true};

// Read-only after startup, so workers can use it without a mutex
unordered_map<string, string> number_words;

void init_number_words()
{
    const char *words[50] = {
        "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT", "NINE", "TEN",
        "ELEVEN", "TWELVE", "THIRTEEN", "FOURTEEN", "FIFTEEN", "SIXTEEN", "SEVENTEEN",
        "EIGHTEEN", "NINETEEN", "TWENTY",
        "TWENTY-ONE", "TWENTY-TWO", "TWENTY-THREE", "TWENTY-FOUR", "TWENTY-FIVE",
        "TWENTY-SIX", "TWENTY-SEVEN", "TWENTY-EIGHT", "TWENTY-NINE", "THIRTY",
        "THIRTY-ONE", "THIRTY-TWO", "THIRTY-THREE", "THIRTY-FOUR", "THIRTY-FIVE",
        "THIRTY-SIX", "THIRTY-SEVEN", "THIRTY-EIGHT", "THIRTY-NINE", "FORTY",
        "FORTY-ONE", "FORTY-TWO", "FORTY-THREE", "FORTY-FOUR", "FORTY-FIVE",
        "FORTY-SIX", "FORTY-SEVEN", "FORTY-EIGHT", "FORTY-NINE", "FIFTY"
    };

    for (int i = 0; i < 50; i++)
        number_words[to_string(i + 1)] = words[i];
}

// ---- Worker thread function ----
void worker_loop(int worker_id)
{
    while (true)
    {
        int client_fd = -1;

        {
            unique_lock<mutex> lock(queue_mutex);
            // Wait until queue has a client or server is shutting down
            queue_cv.wait(lock, [] {
                return !client_queue.empty() || !running;
            });

            if (!running && client_queue.empty())
                return; // exit thread cleanly

            client_fd = client_queue.front();
            client_queue.pop();
        } // lock released here so other workers can pop while we talk to client

        char buffer[1024];
        ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
        if (n > 0)
        {
            string key(buffer, n);

            // Remove trailing whitespace such as "\n"
            while (!key.empty() && isspace(static_cast<unsigned char>(key.back())))
                key.pop_back();

            string reply = "NOT FOUND\n";
            auto it = number_words.find(key);
            if (it != number_words.end())
                reply = it->second + "\n";

            send(client_fd, reply.c_str(), reply.size(), 0);
        }
        else if (n == 0)
        {
            cout << "[worker " << worker_id << "] Client disconnected\n";
        }
        else
        {
            perror("recv");
        }

        close(client_fd);
    }
}

int main()
{
    // 0. Fill the lookup table before any worker thread starts
    init_number_words();

    // 1. Create listening socket
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        perror("socket");
        return 1;
    }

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

    // 4. Listen (backlog 128 so burst of 1000 connections doesn't drop SYNs)
    if (listen(socket_fd, 128) < 0)
    {
        perror("listen");
        close(socket_fd);
        return 1;
    }

    cout << "Server listening on 127.0.0.1:8080 (thread pool)\n";

    // 5. Spawn worker threads
    const int WORKER_COUNT = 8;
    vector<thread> workers;
    for (int i = 0; i < WORKER_COUNT; i++)
    {
        workers.emplace_back(worker_loop, i);
    }

    // 6. Main thread: accept loop, push client_fd to queue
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

        {
            lock_guard<mutex> lock(queue_mutex);
            client_queue.push(client_fd);
        }
        queue_cv.notify_one(); // wake one sleeping worker
    }

    // Unreachable unless you add a shutdown signal
    for (auto &t : workers)
        t.join();
    close(socket_fd);
    return 0;
}