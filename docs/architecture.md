# Architecture

The organizer and spectator use the same C++ executable in different modes. The organizer applies changes through the domain model. The spectator process serves a read-only projection of the same SQLite file.

![Runtime diagram showing the organizer and spectator processes, domain model, and shared SQLite file](figures/architecture.svg)

## Components

| Location | Responsibility |
|---|---|
| `src/main.cpp` | Parses the launch arguments and locates the web assets next to the executable |
| `src/server/` | Parses HTTP and form bodies and dispatches sockets through a bounded worker pool |
| `src/app/` | Maps routes and actions to domain operations, checks cross-tournament scheduling conflicts, and serializes JSON |
| `src/domain/` | Builds fixtures, validates results, calculates standings, and handles dependent matches |
| `src/storage/` | Manages SQLite connections, migrations, transactions, legacy import, and replay |
| `web/js/tournament/` | Renders organizer fixtures, standings, match editors, and CSV export |
| `web/js/catalog/` | Renders the directory, rosters, history, archive, and journal |
| `web/js/viewer.js` | Polls and renders the spectator projection |

## Request and transaction lifecycle

1. An HTTP worker parses the request. The application identifies the route and acquires its SQLite mutex for data operations.
2. A read or result preview runs in a read transaction. A mutation starts an immediate transaction and loads current state.
3. The application invokes the relevant rules on the tournament, then persists the changed record and an audit entry when applicable.
4. After serialization and commit, the application returns the response. An exception rolls the transaction back. A rejected request leaves the previous database state intact.

`Tournament` owns its ordered entries and derived rounds. `TournamentStore` stores the inputs needed to reconstruct rounds. The organizer browser sends form actions and replaces its view state from each successful response. The spectator page polls every ten seconds and refreshes when the projection changes.

## Boundaries

- The organizer listens on `127.0.0.1`. Its audit author is a browser-supplied label, with a default local organizer label.
- The optional spectator process accepts GET requests and opens the database read-only. Its projection excludes archived tournaments, directory lists, catalog identifiers, and audit events.
- Scheduling conflict checks span active tournaments and use catalog identity for known entrants. A team is treated as an entrant. Team members are not expanded into individual scheduling commitments.
