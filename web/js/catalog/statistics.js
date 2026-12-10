"use strict";

let statsKind = "player";
let statsId = 0;

function renderStatistics(panel, state) {
    const header = node("header", "overview");
    header.append(node("h1", "", "Статистика"));
    const content = node("div", "catalog-card statistics-card");
    const filters = node("div", "stats-filters");
    const kinds = selectField("kind", "Категория", [["player", "Игроки"], ["team", "Команды"]]);
    kinds.querySelector("select").value = statsKind;
    kinds.addEventListener("change", (event) => {
        statsKind = event.target.value;
        statsId = 0;
        renderStatistics(panel, state);
        panel.querySelector('[name="kind"]').focus();
    });
    filters.append(kinds);
    const items = statsKind === "player" ? state.players : state.teams;
    if (items.length) {
        const selected = items.find((item) => item.id === statsId) ?? items[0];
        const picker = selectField("entity", statsKind === "player" ? "Игрок" : "Команда",
            items.map(({ id, name }) => [id, name]));
        picker.querySelector("select").value = selected.id;
        picker.addEventListener("change", (event) => {
            statsId = Number(event.target.value);
            renderStatistics(panel, state);
            panel.querySelector('[name="entity"]').focus();
        });
        filters.append(picker);
        const history = [];
        for (const tournament of state.tournaments) {
            const participant = tournament.entries.findIndex(({ kind, id }) => kind === statsKind && id === selected.id);
            if (participant < 0) continue;
            const row = tournament.standings.find((item) => item.participant === participant);
            history.push({ tournament, row });
        }
        content.append(filters);
        const totals = (key) => history.reduce((sum, item) => sum + item.row[key], 0);
        const stats = node("dl", "stats");
        for (const [label, value] of [["Турниры", history.length], ["Матчи", totals("played")],
            ["Победы", totals("wins")]]) {
            const item = node("div");
            item.append(node("dt", "", label), node("dd", "", String(value)));
            stats.append(item);
        }
        content.append(stats, node("h2", "history-title", "История участия"));
        if (history.length) {
            const records = history.map(({ tournament, row }) => [tournament.name,
                tournament.finished ? row.place || "—" : "В процессе",
                row.played, row.wins, row.draws, row.losses]);
            content.append(dataTable(["Турнир", "Место", "Матчи", "Победы", "Ничьи", "Поражения"],
                records, "История участия"));
        } else content.append(node("p", "", "Участий пока нет."));
    } else content.append(filters, node("p", "", "В справочнике пока нет записей этой категории."));
    panel.replaceChildren(header, content);
}
