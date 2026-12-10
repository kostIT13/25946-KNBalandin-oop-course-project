"use strict";

const openLeagueRounds = new Map();

function roundRobin(tournament) {
    const contents = node("div", "fixture-panel");
    const standing = tournament.standings.map((row) => [row.place, tournament.participants[row.participant],
        row.played, row.wins, row.draws, row.losses, row.scored - row.conceded, row.points]);
    contents.append(node("h2", "", "Турнирная таблица"),
        node("p", "muted", "Победа — 3 очка, ничья — 1. При равенстве сравниваются разница счёта и набранные голы или очки."),
        dataTable(["Место", "Участник", "Игры", "Победы", "Ничьи", "Поражения", "Разница", "Очки"],
            standing, "Турнирная таблица"));
    if (!openLeagueRounds.has(tournament.id)) openLeagueRounds.set(tournament.id, new Set([0]));
    const expanded = openLeagueRounds.get(tournament.id);
    tournament.rounds.forEach((matches, index) => {
        const section = node("details", "round-details");
        section.open = expanded.has(index);
        section.addEventListener("toggle", () => {
            if (!section.isConnected) return;
            if (section.open) expanded.add(index);
            else expanded.delete(index);
        });
        const played = matches.filter((match) => match.score).length;
        section.append(node("summary", "", "Тур " + (index + 1) + " · " + played + " / " + matches.length));
        const cards = node("div", "round-cards");
        cards.append(...matches.map((match) => matchCard(tournament, match)));
        section.append(cards);
        contents.append(section);
    });
    return contents;
}
