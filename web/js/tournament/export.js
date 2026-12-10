"use strict";

function downloadCsv(filename, rows) {
    const cell = (value) => {
        const raw = String(value ?? "");
        const text = typeof value === "string" && /^\s*[=+\-@]/.test(raw) ? "'" + raw : raw;
        return '"' + text.replaceAll('"', '""') + '"';
    };
    const content = "\uFEFF" + rows.map((row) => row.map(cell).join(";")).join("\r\n") + "\r\n";
    const url = URL.createObjectURL(new Blob([content], { type: "text/csv;charset=utf-8" }));
    const link = node("a");
    link.href = url;
    link.download = filename;
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function exportStandings(tournament) {
    const rows = [["Турнир", "Итоги", "Место", "Участник", "Игры", "Победы", "Ничьи", "Поражения",
        "Набрано", "Пропущено", "Турнирные очки"]];
    for (const row of tournament.standings) {
        rows.push([tournament.name, tournament.finished ? "Итоговые" : "Предварительные", row.place || "",
            tournament.participants[row.participant], row.played, row.wins, row.draws, row.losses,
            row.scored, row.conceded, tournament.format === "round_robin" ? row.points : ""]);
    }
    downloadCsv("tournament-" + tournament.id + "-standings.csv", rows);
}

function exportMatches(tournament) {
    const rows = [["Турнир", "Тур", "Матч", "Первый участник", "Второй участник", "Счёт первого",
        "Счёт второго", "Статус", "Дата и время", "Площадка", "Длительность", "Игры серии"]];
    tournament.rounds.forEach((round, index) => {
        for (const match of round) {
            const label = match.group >= 0 ? groupLabel(match.group) :
                tournament.format === "round_robin" ? index + 1 : roundName(tournament.rounds.length - index - 1);
            const status = match.technical ? "Технический результат" : match.score ? "Завершён" :
                match.winner >= 0 ? "Проход без игры" : "Ожидается";
            rows.push([tournament.name, label, match.id + 1, tournament.participants[match.first],
                tournament.participants[match.second], match.score?.[0], match.score?.[1], status, match.time, match.venue,
                match.time ? match.minutes : "", match.games.map((game) => game.join(":")).join(" / ")]);
        }
    });
    downloadCsv("tournament-" + tournament.id + "-matches.csv", rows);
}
