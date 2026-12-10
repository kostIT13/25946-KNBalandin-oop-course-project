"use strict";

const byId = (id) => document.getElementById(id);
let viewerTournaments = [];
let viewerSelected = Number(location.hash.slice(1));
let lastSnapshot = "";

function publicStandings(tournament, table, title) {
    const section = node("section", "catalog-card");
    section.append(node("h2", "", title));
    section.append(dataTable(["Место", "Участник", "Матчи", "Победы", "Очки"],
        table.map((row) => [row.place || "—", tournament.participants[row.participant],
            row.played, row.wins, row.points]), title));
    return section;
}

function renderViewer() {
    const content = byId("viewer-content");
    const status = byId("viewer-status");
    const selector = byId("viewer-select");
    selector.replaceChildren();
    content.replaceChildren();
    const tournament = viewerTournaments.find(({ id }) => id === viewerSelected) ?? viewerTournaments[0];
    if (!tournament) {
        byId("viewer-title").textContent = "Турниры";
        status.hidden = false;
        status.textContent = "Активных турниров пока нет.";
        return;
    }
    viewerSelected = tournament.id;
    status.hidden = true;
    byId("viewer-title").textContent = tournament.name;
    const field = selectField("tournament", "Выберите турнир", viewerTournaments.map(({ id, name }) => [id, name]));
    field.querySelector("select").value = tournament.id;
    field.addEventListener("change", (event) => {
        viewerSelected = Number(event.target.value);
        history.replaceState(null, "", "#" + viewerSelected);
        renderViewer();
        selector.querySelector("select").focus();
    });
    selector.append(field);

    const winner = tournament.finished && tournament.champion >= 0 ? tournament.participants[tournament.champion] : "";
    if (winner) content.append(node("p", "viewer-winner", "Победитель · " + winner));
    if (tournament.rounds.length && tournament.format === "round_robin")
        content.append(publicStandings(tournament, tournament.standings, "Турнирная таблица"));
    if (tournament.rounds.length && tournament.format === "groups") {
        const grid = node("div", "group-tables");
        tournament.groups.forEach((table, index) =>
            grid.append(publicStandings(tournament, table, "Группа " + String.fromCharCode(65 + index))));
        content.append(grid);
    }
    const matchPanel = node("section", "catalog-card");
    const matches = tournament.rounds.flat().filter((match) => match.score || match.winner < 0);
    matchPanel.append(node("h2", "", "Расписание и результаты"));
    if (matches.length) {
        const ordered = [...matches].sort((a, b) => (a.time || "~").localeCompare(b.time || "~") || a.id - b.id);
        matchPanel.append(dataTable(["Матч", "Участники", "Дата и время", "Площадка", "Счёт"],
            ordered.map((match) => [match.id + 1, pairName(tournament, match),
                match.time ? match.time.replace("T", " ") : "—", match.venue || "—",
                match.technical ? resultText(match) + " (технический)" : resultText(match) || "—"]),
            "Расписание и результаты"));
    } else matchPanel.append(node("p", "", "Матчи ещё не сформированы."));
    content.append(matchPanel);
}

async function refreshViewer() {
    try {
        const response = await fetch("/api/spectator");
        if (!response.ok) throw new Error("Не удалось загрузить турниры.");
        const data = await response.text();
        if (data !== lastSnapshot) {
            viewerTournaments = JSON.parse(data).tournaments;
            lastSnapshot = data;
            renderViewer();
        } else if (viewerTournaments.length) byId("viewer-status").hidden = true;
    } catch {
        byId("viewer-status").hidden = false;
        byId("viewer-status").textContent = "Связь с сервером недоступна. Повторяем подключение…";
    } finally {
        setTimeout(refreshViewer, 10000);
    }
}

refreshViewer();
