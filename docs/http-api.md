# HTTP API

The organizer uses a small same-origin API. Mutation requests use a URL-encoded body and the exact content type `application/x-tournament-form`. Responses containing state or validation errors are UTF-8 JSON.

## Routes

| Method and path | Organizer process | Spectator process |
|---|---|---|
| `GET /` | Organizer interface | Spectator interface |
| `GET /spectator` | Spectator preview | Spectator interface |
| `GET /api/tournaments` | Organizer snapshot, including catalog and recent audit items | Unavailable |
| `POST /api/tournaments` | Apply an action or preview a correction | Method rejected |
| `GET /api/spectator` | Spectator snapshot | Spectator snapshot |

Action validation returns HTTP 400 with an `error` string. Unknown routes return 404. Unsupported methods return 405. A mutation with the wrong media type returns 415. HTTP parsing, routing, and internal failures may return plain text.

## Common actions

Include `action` in every form. Tournament actions require `id`, with the exception of `create`. The optional `actor` value is stored as the audit label on mutations.

| Action | Additional fields |
|---|---|
| `create` | `name`, optional `kind=player\|team`, `format=knockout\|round_robin\|groups`, `groups`, `best_of` |
| `create_player`, `create_team` | `name` |
| `roster_add`, `roster_remove`, `roster_replace` | `team`, `player`, and `replacement` for replacement |
| `add`, `enroll`, `replace` | `add` takes `name`. `enroll` takes `kind` and catalog `entry`. `replace` also takes the existing entry's `name`. |
| `move`, `remove`, `withdraw` | `name`, plus `direction=-1\|1` for a move |
| `start` | Optional `draw=ordered\|random\|seeded` |
| `schedule` | `match`, `time`, `venue`, optional `minutes`, and optional conflict `override` |
| `score`, `correct_score` | `match`, `first`, `second`, plus `confirmation` for a correction |
| `series`, `forfeit` | `match`, either `games` such as `4:1,2:0` or `side=1\|2`, and `confirmation` when required |
| `preview_result` | `match`, `intent=score\|series\|forfeit`, and the corresponding result fields |
| `archive`, `restore`, `copy` | `copy` also takes the name of the new draft |

A schedule timestamp has the form `YYYY-MM-DDTHH:MM`. Send an empty time and venue to clear an assignment. A schedule conflict is returned as a readable error. To accept the conflict explicitly, resend the request with the returned message as `override`.

A result preview returns an opaque `confirmation` token and an `affected` array of match IDs with saved results or games. Send the token back with the corresponding mutation after the organizer accepts any resets. The mutation recomputes the token from the current state.

## Response fields

The state response contains `selected`, `players`, `teams`, `events`, and `tournaments`. A tournament includes its numeric ID, participants, entries, standings, group standings, and rounds. Within a tournament, participant positions and match IDs are zero-based. The interface displays match IDs starting at one. A match with no score returns `score: null`. A participant position or winner of `-1` represents an unset slot or an absent winner.

The spectator projection includes active tournaments. Its directory and audit arrays are empty, and entry catalog IDs are zero.

## Example

Read the current organizer state, then create an individual round-robin tournament. The response's `selected` field identifies the new tournament.

```sh
curl http://127.0.0.1:8080/api/tournaments
curl -H "Content-Type: application/x-tournament-form" \
  --data-urlencode "action=create" \
  --data-urlencode "name=Weekend League" \
  --data-urlencode "kind=player" \
  --data-urlencode "format=round_robin" \
  http://127.0.0.1:8080/api/tournaments
```
