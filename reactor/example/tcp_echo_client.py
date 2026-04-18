#!/usr/bin/env python3
import argparse
import asyncio
import os
import random
import signal
import string
from typing import Optional, Tuple

SERVER_HOST = "127.0.0.1"
SERVER_PORT = 6666

MIN_INTERVAL = 2
MAX_INTERVAL = 10
MAX_MSG_LEN = 1023  # strictly less than 1024 chars
MAX_SENDS_PER_CONN = 5

# For printing: "client-ip:port ..."
def fmt_peer(peer: Tuple[str, int]) -> str:
    return f"{peer[0]}:{peer[1]}"


def random_message() -> str:
    # Random printable message; length 1..MAX_MSG_LEN
    length = random.randint(1, MAX_MSG_LEN)
    alphabet = string.ascii_letters + string.digits + " _-.,;:/?+=@#"
    return "".join(random.choice(alphabet) for _ in range(length))


async def recv_loop(
    reader: asyncio.StreamReader,
    client_tag: str,
    stop_evt: asyncio.Event,
) -> None:
    """
    Receive and print server responses until EOF or stop_evt is set.
    """
    try:
        while not stop_evt.is_set():
            # Use a timeout so we can notice stop_evt without waiting forever.
            try:
                data = await asyncio.wait_for(reader.read(4096), timeout=0.5)
            except asyncio.TimeoutError:
                continue

            if not data:
                # EOF from server
                break

            # Print raw bytes as UTF-8 best-effort; keep bytes visible if invalid.
            try:
                text = data.decode("utf-8")
            except UnicodeDecodeError:
                text = data.decode("utf-8", errors="backslashreplace")

            # If server batches multiple lines, print as-is (could include \n).
            print(f"{client_tag} received: {text}", end="" if text.endswith("\n") else "\n")
    except asyncio.CancelledError:
        raise
    except Exception as e:
        print(f"{client_tag} received: <error: {e}>")
    finally:
        stop_evt.set()


async def client_task(conn_id: int, server_host: str, server_port: int) -> None:
    reader: asyncio.StreamReader
    writer: asyncio.StreamWriter
    stop_evt = asyncio.Event()

    try:
        reader, writer = await asyncio.open_connection(server_host, server_port)
    except Exception as e:
        print(f"[conn {conn_id}] connect failed: {e}")
        return

    sock = writer.get_extra_info("sockname")
    # sockname can be None in odd transports, but for TCP it should be (ip,port)
    if isinstance(sock, tuple) and len(sock) >= 2:
        client_ip_port = (sock[0], sock[1])
    else:
        client_ip_port = ("unknown", 0)

    client_tag = fmt_peer(client_ip_port)

    recv_task = asyncio.create_task(recv_loop(reader, client_tag, stop_evt))

    try:
        for i in range(MAX_SENDS_PER_CONN):
            # random interval between 2 and 10 seconds
            await asyncio.sleep(random.uniform(MIN_INTERVAL, MAX_INTERVAL))

            msg = random_message()

            # Send message; add newline so echo servers that are line-based behave nicely.
            payload = (msg + "\n").encode("utf-8")
            writer.write(payload)
            await writer.drain()

            print(f"{client_tag} sent: {msg}")

        # After 5 messages, close connection actively.
        try:
            writer.close()
            await writer.wait_closed()
        except Exception:
            pass

        stop_evt.set()
        await recv_task

    except asyncio.CancelledError:
        stop_evt.set()
        raise
    except Exception as e:
        print(f"{client_tag} sent: <error: {e}>")
        stop_evt.set()
    finally:
        if not recv_task.done():
            recv_task.cancel()
            with contextlib.suppress(Exception):
                await recv_task


async def main_async(total_connections: int, host: str, port: int) -> None:
    tasks = [asyncio.create_task(client_task(i, host, port)) for i in range(total_connections)]
    await asyncio.gather(*tasks)


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(prog="tcp_echo_client")
    p.add_argument(
        "connections",
        type=int,
        help="total number of connections to establish",
    )
    return p.parse_args()


def main() -> None:
    args = parse_args()
    if args.connections <= 0:
        raise SystemExit("connections must be > 0")

    # Make randomness different each run, but deterministic if PYTHONHASHSEED etc.
    random.seed(os.urandom(16))

    try:
        asyncio.run(main_async(args.connections, SERVER_HOST, SERVER_PORT))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    # contextlib used only in finally; keep import local if you prefer.
    import contextlib
    main()

