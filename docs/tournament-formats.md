# Tournament formats and rules

The draw uses the ordered entry list, a randomized list, or a seeded distribution. Seeded distribution is available for elimination and group-stage tournaments. Elimination seeds are placed across the bracket. Group seeds are distributed in alternating directions across groups.

| Format | Fixtures | Ranking and progression |
|---|---|---|
| Single elimination | The bracket uses the next power-of-two capacity. Empty slots give eligible entrants a bye. | The winner advances. The final determines first and second place. Earlier eliminations can share the same place. |
| Round robin | Every pair plays once. An odd-sized field leaves one entrant idle in each round. | Rank by points, score difference, then score for. Entries that remain tied share the same place. |
| Groups and playoffs | Each group plays a round robin. The top two from each group advance to elimination playoffs. | Group ties use the round-robin rules, then the entry's order in the draw. A group winner faces the runner-up of the paired group in the first playoff round. |

The group count is 2, 4, or 8, with a minimum of two entrants per group. Group sizes may differ by one. A win is worth three points, a draw one, and a loss zero in round robin and group matches. Equal scores are rejected in elimination matches. The API reports a single champion only when the format determines one.

## Fixture counts

![Line chart showing match counts for single elimination, round robin, and a four-group format](figures/match-counts.svg)

The chart counts each fixture that requires a result once. Byes and individual games within a series are excluded.

| Entries | Single elimination | Round robin | Four groups and playoffs |
|---:|---:|---:|---:|
| 8 | 7 | 28 | 11 |
| 16 | 15 | 120 | 31 |
| 24 | 23 | 276 | 67 |
| 32 | 31 | 496 | 119 |

For `n` entries, elimination has `n − 1` fixtures, and round robin has `n × (n − 1) / 2`. For `g` groups, sum the round-robin counts for the group sizes, then add `2 × g − 1` playoff fixtures.

## Series and technical results

Elimination can use one game, best of three, or best of five. Each completed game must have a winner. Partial series can be saved, and the match winner is set once a side reaches the required number of game wins. The match score then represents games won. A technical result awards a match win without creating individual games. It awards 1–0 in a group or single-game fixture and the required wins to zero in an elimination series.

## Correcting results

![Result correction flow from preview through confirmation to commit or rejection](figures/result-correction.svg)

A correction in single elimination can clear scores and partial series downstream when it changes the winner. A correction in the group phase can rebuild the playoff bracket when the ordered qualifiers change. Affected schedule entries remain attached to their fixture IDs. A correction that keeps the same knockout winner leaves later results in place. Round-robin corrections update the table without clearing other results.

The correction preview lists affected matches with saved scores or individual games. The commit checks the preview token against current results. If the underlying state changes, the organizer refreshes the preview before retrying.
