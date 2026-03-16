#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fstream>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>
#include <deque>

struct Client
{
    int fd;
    std::string nick = "anon";
    std::string inbuf;
};

static void send_str(int fd, const std::string &s)
{
    send(fd, s.c_str(), s.size(), 0);
}

static int find_fd_by_nick(const std::unordered_map<int, Client> &clients, const std::string &nick)
{
    for (const auto &kv : clients)
    {
        if (kv.second.nick == nick)
        {
            return kv.first;
        }
    }
    return -1;
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cout << "Usage: ./chatserver <port>\n";
        return 1;
    }

    int port = std::stoi(argv[1]);

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    bind(server_fd, (sockaddr*)&addr, sizeof(addr));
    listen(server_fd, 16);

    std::cout << "Server listening on port " << port << std::endl;

    std::unordered_map<int, Client> clients;

    std::unordered_map<std::string, std::deque<std::string>> history;
    const int HISTORY_LIMIT = 20;

    std::ofstream logf("server.log", std::ios::app);

    auto log_line = [&](const std::string &s)
    {
        logf << s << std::endl;
        logf.flush();
    };

    while (true)
    {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_fd, &readfds);

        int maxfd = server_fd;

        for (const auto &kv : clients)
        {
            FD_SET(kv.first, &readfds);
            if (kv.first > maxfd)
            {
                maxfd = kv.first;
            }
        }

        int ready = select(maxfd + 1, &readfds, nullptr, nullptr, nullptr);
        if (ready < 0)
        {
            perror("select");
            break;
        }

        // new connection
        if (FD_ISSET(server_fd, &readfds))
        {
            int client_fd = accept(server_fd, nullptr, nullptr);
            if (client_fd >= 0)
            {
                Client c;
                c.fd = client_fd;
                clients[client_fd] = c;

                send_str(client_fd, "Welcome to the chat server!\n");
                std::cout << "Client connected! fd: " << client_fd << std::endl;
                log_line("Connect fd: " + std::to_string(client_fd));
            }
        }

        // read from clients
        std::vector<int> to_close;

        for (auto &kv : clients)
        {
            int fd = kv.first;
            Client &c = kv.second;

            if (!FD_ISSET(fd, &readfds))
            {
                continue;
            }

            char buf[1024];
            int n = (int)recv(fd, buf, sizeof(buf), 0);

            if (n <= 0)
            {
                to_close.push_back(fd);
                continue;
            }

            c.inbuf.append(buf, buf + n);

            size_t pos;
            while ((pos = c.inbuf.find('\n')) != std::string::npos)
            {
                std::string line = c.inbuf.substr(0, pos + 1);
                c.inbuf.erase(0, pos + 1);

                if (line.rfind("/nick ", 0) == 0)
                {
                    c.nick = line.substr(6);
                    if (!c.nick.empty() && c.nick.back() == '\n')
                    {
                        c.nick.pop_back();
                    }
                    send_str(fd, "Nickname set to " + c.nick + "\n");
                    log_line("Nick fd: " + std::to_string(fd) + " nick: " + c.nick);
                }
                else if (line.rfind("/ls", 0) == 0)
                {
                    std::string out = "People:";
                    for (const auto &kv2 : clients)
                    {
                        out += " " + kv2.second.nick;
                    }
                    out += "\n";
                    send_str(fd, out);
                    log_line("LS fd: " + std::to_string(fd) + " nick: " + c.nick);
                }
                else if (line.rfind("/history", 0) == 0)
                {
                    auto it_hist = history.find(c.nick);

                    if (it_hist == history.end() || it_hist->second.empty())
                    {
                        send_str(fd, "No history yet.\n");
                    }
                    else
                    {
                        send_str(fd, "Your recent messages:\n");
                        for (const std::string &entry : it_hist->second)
                        {
                            send_str(fd, entry + "\n");
                        }
                    }

                    log_line("History nick: " + c.nick);
                }
                else if (line.rfind("/msg @", 0) == 0)
                {
                    // /msg @nick *message*
                    size_t space_after_nick = line.find(' ', 6);
                    if (space_after_nick == std::string::npos)
                    {
                        send_str(fd, "Error. usage: /msg @nick message\n");
                    }
                    else
                    {
                        std::string target = line.substr(6, space_after_nick - 6);
                        std::string message = line.substr(space_after_nick + 1);
                    
                        // remove newline from message
                        if (!message.empty() && message.back() == '\n')
                        {
                            message.pop_back();
                        }
                    
                        int target_fd = find_fd_by_nick(clients, target);
                        if (target_fd < 0) // fail
                        {
                            send_str(fd, "Error. user not found\n");
                            log_line("DM failed from: " + c.nick + " to: " + target);
                        }
                        else // success
                        {
                            send_str(target_fd, "DM from " + c.nick + ": " + message + "\n");
                            send_str(fd, "DM sent to " + target + "\n");
                            log_line("DM from: " + c.nick + " to: " + target + " msg: " + message);

                            history[c.nick].push_back("To " + target + ": " + message);
                            if ((int)history[c.nick].size() > HISTORY_LIMIT)
                            {
                                history[c.nick].pop_front();
                            }
                            history[target].push_back("From " + c.nick + ": " + message);
                            if ((int)history[target].size() > HISTORY_LIMIT)
                            {
                                history[target].pop_front();
                            }
                        }
                    }
                }
                else if (line.rfind("/msg ", 0) == 0)
                {
                    send_str(fd, "Error: use: /msg @nick message\n");
                }
                
                else if (line.rfind("/quit", 0) == 0)
                {
                    send_str(fd, "Disconnected.\n");
                    log_line("Quit fd: " + std::to_string(fd) + " nick: " + c.nick);
                    to_close.push_back(fd);
                    break;
                }
                else
                {
                    send_str(fd, "Unknown command.\n");
                }
            }
        }

        for (int fd : to_close)
        {
            auto it = clients.find(fd);
            if (it != clients.end())
            {
                std::cout << "Client disconnected fd: " << fd << " nick: " << it->second.nick << std::endl;
                log_line("Disconnected fd: " + std::to_string(fd) + " nick: " + it->second.nick);
                close(fd);
                clients.erase(it);
            }
        }
    }

    close(server_fd);
    return 0;
}
