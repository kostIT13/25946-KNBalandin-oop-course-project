import http.client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time
from urllib.parse import urlencode


class Server:
    """Run the real server against a fixture database on a temporary port."""

    def __init__(self, database, spectators=False):
        self.database = database
        self.spectators = spectators

    def __enter__(self):
        executable = Path(os.environ["TOURNAMENT_SERVER"]).resolve(strict=True)
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
            probe.bind(("127.0.0.1", 0))
            self.port = probe.getsockname()[1]
        command = [str(executable), str(self.port), str(self.database)]
        if self.spectators:
            command.append("--spectators")
        self.log = tempfile.TemporaryFile()
        try:
            self.process = subprocess.Popen(
                command, cwd=self.database.parent, stdout=self.log, stderr=subprocess.STDOUT
            )
        except BaseException:
            self.log.close()
            raise
        try:
            deadline = time.monotonic() + 8
            while time.monotonic() < deadline and self.process.poll() is None:
                try:
                    endpoint = "/api/spectator" if self.spectators else "/api/tournaments"
                    if self.request(endpoint)[0] == 200:
                        return self
                except (OSError, http.client.HTTPException):
                    pass
                time.sleep(0.05)
            self.log.seek(0)
            detail = self.log.read().decode("utf-8", errors="replace").strip()
            raise RuntimeError(f"Server did not start on port {self.port}.\n{detail}")
        except BaseException:
            self.__exit__(None, None, None)
            raise

    def __exit__(self, *_):
        try:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        finally:
            self.log.close()

    def request(self, route, fields=None):
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=1.5)
        try:
            if fields is None:
                connection.request("GET", route)
            else:
                connection.request("POST", route, urlencode(fields), {
                    "Content-Type": "application/x-tournament-form"
                })
            response = connection.getresponse()
            body = response.read().decode("utf-8")
            if response.getheader("Content-Type", "").startswith("application/json"):
                body = json.loads(body)
            return response.status, body
        finally:
            connection.close()
