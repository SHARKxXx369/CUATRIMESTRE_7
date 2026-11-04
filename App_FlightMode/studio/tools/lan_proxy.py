"""Reenviador TCP para exponer FlightMode Studio (corriendo en WSL2) a la red local.

WSL2 en modo NAT sólo es accesible desde el propio Windows (localhost). Este script,
ejecutado en Windows, escucha en todas las interfaces y reenvía a localhost:8800,
para abrir la app desde una tablet o teléfono en la misma red Wi-Fi.
No requiere administrador; Windows pedirá permiso de firewall la primera vez.

    python lan_proxy.py            # escucha :8800 -> localhost:8800
    python lan_proxy.py 8800 8800
"""
import asyncio
import socket
import sys


async def pipe(reader, writer):
    try:
        while data := await reader.read(65536):
            writer.write(data)
            await writer.drain()
    except (ConnectionError, OSError):
        pass
    finally:
        writer.close()


async def handle(client_r, client_w, target_port):
    try:
        server_r, server_w = await asyncio.open_connection("127.0.0.1", target_port)
    except OSError:
        client_w.close()
        return
    await asyncio.gather(pipe(client_r, server_w), pipe(server_r, client_w))


def lan_ips():
    ips = set()
    for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
        ip = info[4][0]
        if not ip.startswith(("127.", "172.")):
            ips.add(ip)
    return sorted(ips)


async def main():
    listen_port = int(sys.argv[1]) if len(sys.argv) > 1 else 8800
    target_port = int(sys.argv[2]) if len(sys.argv) > 2 else 8800
    server = await asyncio.start_server(
        lambda r, w: handle(r, w, target_port), "0.0.0.0", listen_port
    )
    print(f"Reenviando 0.0.0.0:{listen_port} -> localhost:{target_port}")
    for ip in lan_ips():
        print(f"  Desde la tablet/telefono: http://{ip}:{listen_port}/?token=<token>")
    async with server:
        await server.serve_forever()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
