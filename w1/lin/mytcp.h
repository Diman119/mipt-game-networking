#pragma once
#include <arpa/inet.h>
#include <condition_variable>

struct mytcp_socket_data
{
	uint32_t seq = 1u;
	uint32_t ack = 0u;
	uint32_t other_ack = 0u;
	std::mutex mutex;
	std::condition_variable other_ack_cv;
};

constexpr auto header_len = sizeof(mytcp_socket_data::ack) + sizeof(mytcp_socket_data::seq);

void reliable_send(const std::string& msg, mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen);

void send_ack(mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen);

std::string_view process_packet(
	char* buffer, size_t num_bytes, mytcp_socket_data& socket_data, int sfd, sockaddr* dest, socklen_t addrlen);