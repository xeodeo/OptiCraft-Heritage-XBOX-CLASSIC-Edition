"""Buzon 235: UDP log listener for one test run. usage: python escuchar235.py <port> <outfile>"""
import socket, sys
port = int(sys.argv[1]); out = sys.argv[2]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("0.0.0.0", port))
with open(out, "a", encoding="utf-8") as f:
    while True:
        data, _ = s.recvfrom(4096)
        f.write(data.decode("latin-1", "replace")); f.flush()
