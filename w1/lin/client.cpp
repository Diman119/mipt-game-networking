#include <atomic>
#include <condition_variable>
#include <cstring>
#include <iostream>
#include <netdb.h>
#include <string>
#include <thread>
#include <vector>

#include "mytcp.h"
#include "socket_tools.h"


const char* PORT = "2026";

std::atomic<bool> running{true};

std::string buffered_msg;

addrinfo addr_info;
int sfd;

mytcp_socket_data socket_data;

void receive_messages()
{
	constexpr size_t buf_size = 1024;
	char buffer[buf_size];

	while (running)
	{
		memset(buffer, 0, buf_size);

		sockaddr_in socket_in;
		socklen_t socket_len = sizeof(sockaddr_in);
		ssize_t num_bytes =
			recvfrom(sfd, buffer, buf_size - 1, 0, reinterpret_cast<sockaddr*>(&socket_in), &socket_len);
		if (num_bytes > 0)
		{
			auto msg = process_packet(buffer, num_bytes, socket_data, sfd, addr_info.ai_addr, addr_info.ai_addrlen);
			if (!msg.empty())
			{
				std::cout << "\r" << msg << "\n> " << std::flush;
			}
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

void heartbeat_loop()
{
	while (running)
	{
		send_ack(socket_data, sfd, addr_info.ai_addr, addr_info.ai_addrlen); // just send something
		std::this_thread::sleep_for(std::chrono::milliseconds(1000));
	}
}

void handle_input()
{
	char ch = std::cin.get();
	bool is_printable = ch >= 32 && ch <= 126;
	bool is_backspace = ch == 127 || ch == '\b';
	bool is_enter = ch == '\n';

	if (is_printable)
	{
		buffered_msg += ch;
		std::cout << ch << std::flush;
	}
	else if (is_backspace)
	{
		if (!buffered_msg.empty())
		{
			buffered_msg.pop_back();
			std::cout << "\b \b" << std::flush;
		}
	}
	else if (is_enter)
	{
		if (buffered_msg == "/quit")
		{
			running = false;
			std::cout << "\nExiting...\n";
		}
		else if (!buffered_msg.empty())
		{
			std::cout << "\rYou sent: " << buffered_msg << "\n";

			reliable_send(buffered_msg, socket_data, sfd, addr_info.ai_addr, addr_info.ai_addrlen);

			buffered_msg.clear();
			std::cout << "> " << std::flush;
		}
	}
}

int main(int argc, const char** argv)
{
	sfd = create_client("localhost", PORT, &addr_info);
	if (sfd == -1)
	{
		std::cout << "Failed to create a socket\n";
		return 1;
	}

	std::cout << "ChatClient - Type '/quit' to exit\n"
			  << "> ";

	std::thread receiver(receive_messages);
	std::thread heartbeat(heartbeat_loop);

	while (running)
	{
		handle_input();
	}

	receiver.join();
	heartbeat.join();

	return 0;
}
