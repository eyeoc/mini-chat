import socket
import sys
import threading

def reader(sock: socket.socket):
    buf = b""
    while True:
        try:
            data = sock.recv(4096)
        except:
            break

        if not data:
            print("\n[server closed connection]")
            break

        buf += data
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            print(line.decode(errors="replace"))

def main():
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <host> <port>")
        return 1

    host = sys.argv[1]
    port = int(sys.argv[2])

    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect((host, port))

    # read welcome line
    welcome = s.recv(4096)
    print(welcome.decode(errors="replace").strip())

    name = input("Choose a nickname: ").strip()
    s.sendall(("/nick " + name + "\n").encode())

    # start background reader so you can receive messages anytime
    t = threading.Thread(target=reader, args=(s,), daemon=True)
    t.start()

    while True:
        line = input("> ").strip()
        if line == "":
            continue

        s.sendall((line + "\n").encode())

        if line.lower() == "/quit":
            break

    s.close()
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
