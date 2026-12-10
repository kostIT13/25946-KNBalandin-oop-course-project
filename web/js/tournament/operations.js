"use strict";

function tournamentSettings() {
    const settings = node("div", "launch-options");
    const format = selectField("format", "Формат", [
        ["knockout", "На выбывание"], ["round_robin", "Круговой"], ["groups", "Группы и плей-офф"]
    ]);
    const groups = selectField("groups", "Число групп", [[2, "2 группы"], [4, "4 группы"], [8, "8 групп"]]);
    const series = selectField("best_of", "Матчи на выбывание", [
        [1, "Одна игра"], [3, "Серия до 2 побед (Bo3)"], [5, "Серия до 3 побед (Bo5)"]
    ]);
    const update = () => {
        const selectedFormat = format.querySelector("select").value;
        groups.hidden = selectedFormat !== "groups";
        series.hidden = selectedFormat === "round_robin";
        if (series.hidden) series.querySelector("select").value = "1";
    };
    format.addEventListener("change", update);
    settings.append(field("name", "Название", { type: "text", maxLength: 60 }),
        selectField("kind", "Участники", [["player", "Игроки"], ["team", "Команды"]]), format, groups, series);
    update();
    return settings;
}

function expectedMatches(tournament) {
    const n = tournament.participants.length;
    if (tournament.format === "round_robin") return n * (n - 1) / 2;
    if (tournament.format === "knockout") return Math.max(0, n - 1);
    const groups = tournament.groupCount;
    if (n < groups * 2) return 0;
    const size = Math.floor(n / groups);
    return groups * size * (size - 1) / 2 + n % groups * size + groups * 2 - 1;
}

const openGroupPanels = new Map();

function groupLabel(group) {
    return "Группа " + String.fromCharCode(65 + group);
}

function groupStage(tournament) {
    const container = node("div", "fixture-panel");
    container.append(node("h2", "", "Групповой этап"),
        node("p", "muted", "По два участника из каждой группы выходят в плей-офф. Места определяются по очкам, разнице счёта, набранным голам или очкам и порядку посева."));
    if (!openGroupPanels.has(tournament.id)) openGroupPanels.set(tournament.id, new Set([0]));
    const expanded = openGroupPanels.get(tournament.id);
    for (const [group, standings] of tournament.groups.entries()) {
        const section = node("details", "round-details");
        section.open = expanded.has(group);
        section.addEventListener("toggle", () => {
            if (!section.isConnected) return;
            if (section.open) expanded.add(group);
            else expanded.delete(group);
        });
        const title = groupLabel(group);
        section.append(node("summary", "", title), dataTable(["Место", "Участник", "Матчи", "Разница", "Очки"],
            standings.map(({ place, participant, played, scored, conceded, points }) =>
                [place, tournament.participants[participant], played, scored - conceded, points]), title));
        const matches = node("div", "round-cards");
        matches.append(...tournament.rounds.slice(0, tournament.groupRounds).flat()
            .filter((match) => match.group === group).map((match) => matchCard(tournament, match)));
        section.append(matches);
        container.append(section);
    }
    container.append(node("h2", "history-title", "Плей-офф"));
    const rounds = tournament.rounds.slice(tournament.groupRounds);
    if (rounds.length) container.append(playoffGrid(tournament, rounds));
    else container.append(node("p", "muted", "Сетка появится после завершения всех групповых матчей."));
    return container;
}

function replaceEntry(name, choices) {
    const picker = selectField("selection", "Новый участник", choices, "Выберите участника");
    openEditor("Заменить участника", "Заменить", { action: "replace", name }, picker);
    editing.beforeSubmit = ({ selection }) => {
        const [kind, entry] = selection.split(":");
        return { kind, entry };
    };
}
