#include "mytcp.h"

#include <cstring>
#include <iostream>
#include <vector>

void reliable_send(const std::string& msg, mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen)
{
	std::vector<char> buffer(msg.size() + header_len);

	std::memcpy(buffer.data(), &socket_data.seq, sizeof(socket_data.seq));
	std::memcpy(buffer.data() + sizeof(socket_data.seq), &socket_data.ack, sizeof(socket_data.ack));
	std::memcpy(buffer.data() + header_len, msg.c_str(), msg.size());

	while (true)
	{
		ssize_t res = sendto(sfd, buffer.data(), buffer.size(), 0, dest, addrlen);
		if (res == -1)
		{
			std::cout << strerror(errno) << std::endl;
			break;
		}

		std::unique_lock lock(socket_data.mutex);
		socket_data.other_ack_cv.wait_for(lock, std::chrono::seconds(1),
			[&socket_data]
			{
				return socket_data.seq <= socket_data.other_ack;
			});
		if (socket_data.seq <= socket_data.other_ack)
		{
			++socket_data.seq;
			break;
		}

		std::cout << "Warning: ack wait timeout, sending again\n" << std::flush;
	}
}

void send_ack(mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen)
{
	uint32_t buffer[2];
	buffer[0] = 0u;
	{
		std::lock_guard guard(socket_data.mutex);
		buffer[1] = socket_data.ack;
	}

	ssize_t res = sendto(sfd, buffer, sizeof(buffer), 0, dest, addrlen);
	if (res == -1)
	{
		std::cout << strerror(errno) << std::endl;
	}
}

std::string_view process_packet(
	char* buffer, size_t num_bytes, mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen)
{
	if (num_bytes < header_len)
	{
		std::cout << "Error: packet too small\n" << std::flush;
		return {nullptr, 0};
	}

	uint32_t seq, ack;
	std::memcpy(&seq, buffer, sizeof(socket_data.seq));
	std::memcpy(&ack, buffer + sizeof(socket_data.seq), sizeof(socket_data.ack));
	auto msg_len = num_bytes - header_len;

	if (msg_len > 0)
	{
		if (seq == socket_data.ack + 1)
		{
			std::lock_guard guard(socket_data.mutex);
			socket_data.ack = seq;
		}
		else if (seq == socket_data.ack)
		{
			std::cout << "Warning: duplicate packet\n" << std::flush;
			msg_len = 0;
		}
		else if (seq > socket_data.ack + 1)
		{
			std::cout << "Warning: packet loss\n" << std::flush;
		}
		send_ack(socket_data, sfd, dest, addrlen);
	}

	if (ack > socket_data.other_ack)
	{
		{
			std::lock_guard guard(socket_data.mutex);
			socket_data.other_ack = ack;
		}
		socket_data.other_ack_cv.notify_all();
	}

	return {buffer + header_len, msg_len};
}