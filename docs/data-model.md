# SQLite data model

The current schema is version 3. The diagram shows declared foreign-key relationships. A question mark marks a nullable reference.

![SQLite relationship diagram showing all nine tables and their primary keys](figures/database.svg)

## Stored records

| Table | Stored information |
|---|---|
| `players`, `teams` | Directory entries with a numeric identifier and unique name within each directory |
| `team_members` | A player-to-team association keyed by both identifiers |
| `tournaments` | Name, entry type, start and archive flags, format, draw, group count, and playoff series length |
| `tournament_entries` | Ordered display names, withdrawal flags, and an optional link to a player or team |
| `match_scores` | Completed match scores and the technical-result flag |
| `match_schedule` | Local start timestamp, venue, and duration in minutes |
| `match_games` | Individual game scores in a series, available while the series is in progress |
| `audit_log` | UTC timestamp, supplied actor label, summary, and an optional tournament reference |

Group-stage tournaments have a positive `group_count`. This field distinguishes them from single elimination even though both use the same base SQL `format` value. Legacy entries imported from text carry a display name without a catalog link.

## Reconstructing a tournament

The store loads the entries in position order and rebuilds the draw. A randomized draw persists the shuffled entry order. The store replays completed scores in match-ID order, which lets group results instantiate playoffs before their scores are applied. It then loads individual games and schedules. The three match tables reference the tournament and share a logical match ID assigned by the domain model. There is no separate SQLite fixtures table.

The application saves a changed tournament, its children, and the audit event in one transaction. The organizer API shows the most recent 200 audit entries. The table retains earlier entries.

## Schema and legacy upgrades

| Version | Changes |
|---|---|
| 1 | Directory, rosters, tournament entries, and elimination scores |
| 2 | Round robin, stored draw, match schedules, and a score table supporting draws and match IDs through 495 |
| 3 | Groups, series games, technical results, withdrawal flags, duration, archive status, and audit events |

The organizer upgrades older SQLite schemas at startup in a transaction. The spectator process expects a database that the organizer has already initialized or upgraded. Stop the previous organizer process before opening the same database with an updated server.

For a new database, the organizer checks for a same-stem `.txt` file next to the requested SQLite file. Invoking the server with the old `.txt` path selects the same-stem `.sqlite3` path. The import runs once and preserves the original text file. Without a legacy file, a new database starts with the demonstration tournament.
