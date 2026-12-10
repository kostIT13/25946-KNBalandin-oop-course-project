"use strict";

function copyTournament(tournament) {
    const title = (tournament.name + " (копия)").slice(0, 60);
    const contents = node("div", "launch-options");
    contents.append(field("name", "Название копии", { type: "text", maxLength: 60, value: title }),
        node("p", "muted", "В копию войдут участники и регламент. Матчи будут сформированы при старте."));
    openEditor("Скопировать турнир", "Скопировать", { action: "copy", id: tournament.id }, contents, "players");
}

function tournamentActions(tournament) {
    const actions = [button("Скопировать", "secondary", () => copyTournament(tournament))];
    if (tournament.archived) actions.push(button("Восстановить", "primary", () => restoreTournament(tournament)));
    else if (tournament.finished)
        actions.push(button("В архив", "secondary", () =>
            openEditor("Архивировать турнир?", "В архив", { action: "archive", id: tournament.id },
                node("p", "", tournament.name + " исчезнет из списка активных турниров и со страницы зрителя. Его можно восстановить из архива."))));
    byId("management-actions").replaceChildren(...actions);
}

function restoreTournament(tournament) {
    openEditor("Восстановить турнир?", "Восстановить",
        { action: "restore", id: tournament.id }, node("p", "", tournament.name));
}

function setArchiveLocation() {
    catalogView = "archive";
    history.replaceState(null, "", "#archive");
}

function renderArchive(panel, records) {
    const header = node("header", "overview");
    header.append(node("h1", "", "Архив"));
    const content = node("div", "catalog-card statistics-card");
    const list = node("ul", "fixture-list");
    for (const tournament of records.filter((record) => record.archived)) {
        const item = node("li");
        const actions = node("div", "compact-actions");
        actions.append(button("Открыть", "secondary", () => {
            if (busy) return;
            select(tournament.id);
            view = "bracket";
            render();
            byId("bracket-tab").focus();
        }), button("Скопировать", "secondary", () => copyTournament(tournament)),
            button("Восстановить", "primary", () => restoreTournament(tournament)));
        item.append(node("strong", "player-name", tournament.name), actions);
        list.append(item);
    }
    if (list.childElementCount) content.append(list);
    else content.append(node("p", "", "В архиве пока нет турниров."));
    panel.replaceChildren(header, content);
}

function renderJournal(panel, records, events) {
    const header = node("header", "overview");
    header.append(node("h1", "", "Журнал изменений"));
    const card = node("div", "catalog-card statistics-card");
    const author = field("author", "Имя для новых записей", {
        type: "text", maxLength: 50, required: false, value: localStorage.getItem("tournament-author") || ""
    });
    const saved = node("span", "muted");
    saved.setAttribute("role", "status");
    const form = actionForm(author, "Сохранить имя", (data) => {
        localStorage.setItem("tournament-author", data.get("author").trim());
        saved.textContent = "Имя сохранено для этого браузера.";
    });
    card.append(form, saved);
    if (events.length) {
        const names = new Map(records.map(({ id, name }) => [id, name]));
        card.append(dataTable(["Время", "Автор", "Турнир", "Изменение"],
            events.map(({ time, actor, id, summary }) =>
                [new Date(time).toLocaleString("ru-RU"), actor, names.get(id) || "—", summary]), "Последние 200 изменений"));
    } else card.append(node("p", "", "Изменений пока нет."));
    panel.replaceChildren(header, card);
}
