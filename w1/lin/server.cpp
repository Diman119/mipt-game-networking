#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <ranges>
#include <unordered_map>

#include "socket_tools.h"


const char* PORT = "2026";

int sfd;

int get_random(int from, int to)
{
	static std::random_device rd;
	static std::mt19937 engine(rd());
	std::uniform_int_distribution distribution(from, to);
	return distribution(engine);
}

struct client_info
{
	sockaddr_in address;
	std::chrono::time_point<std::chrono::steady_clock> last_seen_time;
};

struct duel_info
{
	std::string task;
	std::string answer;
	std::string p1_key;
	std::string p2_key;

	void generate()
	{
		p1_key = p2_key = "";
		int a = get_random(11, 99);
		int b = get_random(2, 9);
		int c = get_random(10, a * b);
		answer = std::to_string(a * b - c);
		task = std::to_string(a) + " * " + std::to_string(b) + " - " + std::to_string(c) + " = ?";
	}
};

std::unordered_map<std::string, client_info> client_info_map;
duel_info current_duel{};

std::string address_to_key(const sockaddr_in& address)
{
	std::string result = inet_ntoa(address.sin_addr);
	result += ':';
	result += std::to_string(address.sin_port);
	return result;
}

void send_to_client(const std::string& msg, const sockaddr_in* address)
{
	ssize_t res = sendto(sfd, msg.c_str(), msg.size(), 0, reinterpret_cast<const sockaddr*>(address), sizeof(*address));
	if (res == -1)
	{
		std::cout << strerror(errno) << std::endl;
	}
}

void broadcast(const std::string& msg)
{
	for (const auto& info : client_info_map | std::views::values)
	{
		send_to_client(msg, &info.address);
	}
}

void process_message(const sockaddr_in& from, const std::string_view& msg)
{
	const auto now = std::chrono::steady_clock::now();
	const auto key = address_to_key(from);

	{
		auto it = client_info_map.find(key);
		if (it == client_info_map.end())
		{
			std::cout << "Client (" << key << ") connected" << std::endl;
			client_info_map.emplace(key, client_info{from, now});
		}
		else
		{
			it->second.last_seen_time = now;
		}
	}

	if (msg == "/hb")
	{
		return;
	}

	if (msg.starts_with("/all "))
	{
		auto forwarded_msg = '(' + key + "): ";
		forwarded_msg += msg.substr(5);
		broadcast(forwarded_msg);
		return;
	}

	if (msg.starts_with("/w "))
	{
		size_t port_end = msg.find(' ', 3);
		if (port_end == std::string::npos)
		{
			return;
		}

		auto port_str = msg.substr(3, port_end - 3);

		// assume target is on the same ip as sender because sender specifies only port
		std::string target_key = inet_ntoa(from.sin_addr);
		target_key += ':';
		target_key += port_str;

		auto it = client_info_map.find(target_key);
		if (it == client_info_map.end())
		{
			std::string error_msg = "Error: no client with port ";
			error_msg += port_str;
			send_to_client(error_msg, &from);
			return;
		}

		auto forwarded_msg = '(' + key + "): ";
		forwarded_msg += msg.substr(port_end + 1);
		send_to_client(forwarded_msg, &it->second.address);

		return;
	}

	if (msg == "/duel")
	{
		if (current_duel.p1_key.empty())
		{
			current_duel.p1_key = key;
			return;
		}

		if (current_duel.p2_key.empty())
		{
			current_duel.p2_key = key;
			send_to_client(current_duel.task, &from);
			send_to_client(current_duel.task, &client_info_map[current_duel.p1_key].address);
			return;
		}

		send_to_client("Error: duel already has 2 players", &from);
		return;
	}

	if (msg.starts_with("/answer "))
	{
		if (current_duel.p2_key.empty())
		{
			send_to_client("Error: duel has not started yet", &from);
			return;
		}

		if (key != current_duel.p1_key && key != current_duel.p2_key)
		{
			send_to_client("Error: you are not a participant of current duel", &from);
			return;
		}

		if (current_duel.answer != msg.substr(8))
		{
			send_to_client("Wrong answer", &from);
			return;
		}

		current_duel.generate();
		std::string winner_msg = std::to_string(from.sin_port);
		winner_msg += " is the winner!";
		broadcast(winner_msg);
		return;
	}

	std::cout << "(" << key << "): " << msg << std::endl;
}

void check_clients_alive()
{
	const auto now = std::chrono::steady_clock::now();

	for (auto it = client_info_map.begin(), end = client_info_map.end(); it != end;)
	{
		if (std::chrono::duration_cast<std::chrono::milliseconds>(now - it->second.last_seen_time).count() < 3000)
		{
			++it;
			continue;
		}

		const auto to_erase = it;
		++it;

		std::cout << "Client (" << to_erase->first << ") disconnected" << std::endl;
		client_info_map.erase(to_erase);
	}
}

int main(int argc, const char** argv)
{
	sfd = create_server(PORT);
	if (sfd == -1)
	{
		std::cout << "Failed to create a socket\n";
		return 1;
	}

	std::cout << "ChatServer - Listening!\n";

	fd_set read_set;
	FD_ZERO(&read_set);

	constexpr size_t buf_size = 1024;
	char buffer[buf_size];

	auto last_client_check = std::chrono::steady_clock::now();
	current_duel.generate();

	while (true)
	{
		const auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_client_check).count() > 1000)
		{
			check_clients_alive();
			last_client_check = now;
		}

		FD_SET(sfd, &read_set);
		timeval timeout = {0, 100000}; // 100 ms
		select(sfd + 1, &read_set, NULL, NULL, &timeout);

		if (FD_ISSET(sfd, &read_set))
		{
			memset(buffer, 0, buf_size);

			sockaddr_in socket_in;
			socklen_t socket_len = sizeof(sockaddr_in);
			ssize_t num_bytes =
				recvfrom(sfd, buffer, buf_size - 1, 0, reinterpret_cast<sockaddr*>(&socket_in), &socket_len);
			if (num_bytes > 0)
			{
				process_message(socket_in, {buffer, static_cast<size_t>(num_bytes)});
			}
		}
	}
	return 0;
}
