cmake_minimum_required(VERSION 3.13)

project(w1)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

SET(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(W1_CLIENT_SOURCES
        client.cpp
        socket_tools.cpp
        mytcp.cpp
)

set(W1_SERVER_SOURCES
        server.cpp
        socket_tools.cpp
        mytcp.cpp
)

add_executable(w1_client ${W1_CLIENT_SOURCES})

add_executable(w1_server ${W1_SERVER_SOURCES})
