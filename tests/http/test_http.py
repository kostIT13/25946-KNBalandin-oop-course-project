from contextlib import closing
from pathlib import Path
import sqlite3
import tempfile
import unittest

from server import Server


class HttpCases(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory(prefix="tournament-http-")
        self.addCleanup(directory.cleanup)
        self.database = Path(directory.name) / "test.sqlite3"

    def change(self, server, status=200, **fields):
        actual, body = server.request("/api/tournaments", fields)
        self.assertEqual(actual, status, body)
        return body

    def tournament(self, server, **settings):
        response = self.change(server, action="create", name="Тестовый кубок", **settings)
        return response["selected"]

    def test_organizer_workflow(self):
        with Server(self.database) as server:
            status, html = server.request("/")
            self.assertEqual(status, 200)
            self.assertIn("/js/app.js", html)
            self.assertEqual(server.request("/js/app.js")[0], 200)
            self.assertEqual(server.request("/css/base.css")[0], 200)
            for name in ("Альфа", "Бета"):
                self.change(server, action="create_player", name=name)
            state = self.change(server, action="create_team", name="Новая команда")
            team_id = next(team["id"] for team in state["teams"] if team["name"] == "Новая команда")
            first, second = [player["id"] for player in state["players"]]
            self.change(server, action="roster_add", team=team_id, player=first)
            state = self.change(server, action="roster_replace", team=team_id, player=first, replacement=second)
            self.assertEqual(next(team["members"] for team in state["teams"] if team["id"] == team_id), [second])
            tournament = self.tournament(server, best_of=3)
            for player in (first, second):
                self.change(server, action="enroll", id=tournament, kind="player", entry=player)
            self.change(server, action="start", id=tournament)
            self.change(server, 400, action="score", id=tournament, match=0, first=2, second=0)
            self.change(server, action="series", id=tournament, match=0, games="4:1")
            preview = self.change(server, action="preview_result", intent="series",
                                  id=tournament, match=0, games="4:1,2:0")
            state = self.change(server, action="series", id=tournament, match=0,
                                games="4:1,2:0", confirmation=preview["confirmation"], actor="Анна")
            record = next(item for item in state["tournaments"] if item["id"] == tournament)
            self.assertTrue(record["finished"])
            self.assertEqual(record["rounds"][0][0]["games"], [[4, 1], [2, 0]])
            self.assertEqual(state["events"][0]["actor"], "Анна")
            self.change(server, action="archive", id=tournament)
            state = self.change(server, action="copy", id=tournament, name="Копия")
            copy = next(item for item in state["tournaments"] if item["id"] == state["selected"])
            self.assertEqual(copy["participants"], ["Альфа", "Бета"])
            self.assertEqual(copy["bestOf"], 3)
            self.assertEqual(copy["rounds"], [])
        with Server(self.database) as server:
            _, state = server.request("/api/tournaments")
            original = next(item for item in state["tournaments"] if item["id"] == tournament)
            self.assertTrue(original["archived"])
            self.assertTrue(original["finished"])

    def test_conflicting_schedule(self):
        with Server(self.database) as server:
            tournament = self.tournament(server, format="round_robin")
            for name in ("Первый", "Второй", "Третий"):
                self.change(server, action="add", id=tournament, name=name)
            self.change(server, action="start", id=tournament)
            self.change(server, action="schedule", id=tournament, match=0,
                        time="2035-09-10T12:00", minutes=45, venue="Зал")
            clash = dict(action="schedule", id=tournament, match=1,
                         time="2035-09-10T12:30", minutes=45, venue="Другой зал")
            rejected = self.change(server, 400, **clash)
            self.assertIn("занят участник", rejected["error"])
            clash["venue"] = "ЗАЛ"
            warning = self.change(server, 400, **clash)
            self.change(server, **clash, override=warning["error"])
            clash["time"] = "2035-09-10T12:45"
            self.change(server, **clash)

    def test_spectator_routes(self):
        with Server(self.database) as server:
            self.change(server, action="create_player", name="Справочная запись")
            organizer, admin_page = server.request("/")
            self.assertEqual(organizer, 200)
            self.assertIn("/js/app.js", admin_page)
            with Server(self.database, spectators=True) as viewer:
                status, page = viewer.request("/")
                self.assertEqual(status, 200)
                self.assertIn("Страница зрителя", page)
                self.assertEqual(viewer.request("/js/viewer.js")[0], 200)
                self.assertEqual(viewer.request("/api/tournaments")[0], 404)
                self.assertEqual(viewer.request("/api/tournaments", {"action": "create"})[0], 405)
                status, state = viewer.request("/api/spectator")
                self.assertEqual(status, 200)
                self.assertTrue(state["tournaments"])
                self.assertEqual(state["players"], [])
                self.assertEqual(state["events"], [])

    def test_migration_from_v2(self):
        fixture = Path(__file__).with_name("schema_v2.sql").read_text(encoding="utf-8")
        with closing(sqlite3.connect(self.database)) as connection, connection:
            connection.executescript(fixture)
        with Server(self.database) as server:
            status, state = server.request("/api/tournaments")
            self.assertEqual(status, 200)
            self.assertEqual(len(state["tournaments"]), 1)
            tournament = state["tournaments"][0]
            self.assertEqual(tournament["name"], "Старый финал")
            self.assertEqual(tournament["champion"], 1)
            self.assertEqual(tournament["rounds"][0][0]["minutes"], 60)
            self.assertEqual(tournament["rounds"][0][0]["venue"], "Старый зал")
        with closing(sqlite3.connect(self.database)) as connection:
            self.assertEqual(connection.execute("PRAGMA user_version").fetchone(), (3,))
            self.assertEqual(connection.execute("PRAGMA integrity_check").fetchone(), ("ok",))
            self.assertEqual(connection.execute("PRAGMA foreign_key_check").fetchall(), [])
