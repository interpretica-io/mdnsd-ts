import socket, signal
# Plain UDP bind on 0.0.0.0:5353, NO SO_REUSEADDR / NO SO_REUSEPORT:
# forces umdns both bind attempts (plain, then SO_REUSEPORT) to fail with EADDRINUSE.
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("0.0.0.0", 5353))
print("OCCUPIER_READY", flush=True)
signal.pause()
