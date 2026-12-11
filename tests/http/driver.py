"""Transport for the GoogleTest HTTP cases. Assertions live in C++."""

from contextlib import closing
import json
from pathlib import Path
import sqlite3
import sys

from server import Server


def run(executable, scenario, directory):
    database = directory / "test.sqlite3"
    initial = scenario.get("initial", "empty")
    if initial == "v2":
        fixture = Path(__file__).with_name("schema_v2.sql").read_text(encoding="utf-8")
        with closing(sqlite3.connect(database)) as connection, connection:
            connection.executescript(fixture)
    elif initial == "empty":
        database.with_suffix(".txt").write_text("BRACKETS1 0\n", encoding="utf-8")

    responses = {}
    for session in scenario["sessions"]:
        with Server(executable, database, spectators=session.get("spectators", False)) as server:
            for step in session["requests"]:
                form = step.get("form")
                if form is not None:
                    form = {
                        key: responses[value["from"]]["body"][value["key"]] if isinstance(value, dict) else value
                        for key, value in form.items()
                    }
                status, body = server.request(step["route"], form)
                responses[step["name"]] = {"status": status, "body": body}

    if scenario.get("inspect_database"):
        with closing(sqlite3.connect(database)) as connection:
            responses["database"] = {
                "version": connection.execute("PRAGMA user_version").fetchone()[0],
                "integrity": connection.execute("PRAGMA integrity_check").fetchone()[0],
                "foreign_keys": connection.execute("PRAGMA foreign_key_check").fetchall(),
            }
    return responses


if __name__ == "__main__":
    executable, input_name, output_name = sys.argv[1:]
    source = Path(input_name)
    scenario = json.loads(source.read_text(encoding="utf-8"))
    result = run(executable, scenario, source.parent)
    Path(output_name).write_text(json.dumps(result, ensure_ascii=False), encoding="utf-8")
