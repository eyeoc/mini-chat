# Mini Chat Server

A simple multi-client chat server written in C++ with a Python command line client.

This project was built to practice TCP networking, socket programming, and handling multiple clients on a single server.

## Features

- Multi-client TCP server using `select()`
- Assigning nicknames to users
- Direct messaging between users
- View connected users
- Personal message history
- Server logging

## Commands

Client commands:

/nick <name>  
set your nickname

/ls  
list connected users

/msg @user message  
send a direct message

/history  
show your recent messages

/quit  
disconnect from the server

## Build

Compile the server:
./build.sh

## Run

Start the server:
./chatserver 5555

Run client:
python3 client/chat_client.py 127.0.0.1 5555

You can run multiple clients in different terminals as multiple users.

## Files

- src/chat_server.cpp : C++ chat server
- client/chat_client.py : Python client
- build.sh : build script
- server.log : server activity log

## Notes

This project uses POSIX sockets and `select()` to support multiple connected clients without multithreading on the server.
