"use strict";

function teamRoster(team) {
    const card = node("section", "catalog-card");
    const title = node("h2", "", "Состав · " + team.name);
    title.tabIndex = -1;
    card.append(title);
    const error = node("p", "error");
    error.hidden = true;
    error.setAttribute("role", "alert");
    const available = players.filter((player) => !team.members.includes(player.id));
    if (available.length) {
        const picker = selectField("player", "Игрок", available.map(({ id, name }) => [id, name]), "Выберите игрока");
        card.append(actionForm(picker, "Включить в состав", async (data, submit) => {
            if (await mutate({ action: "roster_add", team: team.id, player: data.get("player") }, error, submit))
                (byId("catalog").querySelector("select") || byId("catalog").querySelector(".with-roster h2"))?.focus();
        }));
    } else if (!players.length) {
        card.append(node("p", "", "Добавьте игроков в справочник, чтобы собрать состав."));
    }
    card.append(error);
    const list = node("ul", "player-list");
    for (const player of players.filter(({ id }) => team.members.includes(id))) {
        const item = node("li");
        const remove = button("Убрать", "secondary", async () => {
            if (await mutate({ action: "roster_remove", team: team.id, player: player.id }, error, remove))
                byId("catalog").querySelector("select")?.focus();
        });
        remove.setAttribute("aria-label", "Убрать из состава: " + player.name);
        item.append(node("span", "player-name", player.name), remove);
        if (available.length) item.append(button("Заменить", "secondary", () => {
            const picker = selectField("replacement", "Новый игрок", available.map(({ id, name }) => [id, name]), "Выберите игрока");
            openEditor("Заменить " + player.name, "Заменить",
                { action: "roster_replace", team: team.id, player: player.id }, picker);
        }));
        list.append(item);
    }
    if (list.childElementCount) card.append(list);
    else card.append(node("p", "", "Состав пока пуст."));
    return card;
}

function renderCatalog() {
    const panel = byId("catalog");
    if (catalogView === "stats") {
        renderStatistics(panel, { players, teams, tournaments });
        return;
    }
    if (catalogView === "archive") {
        renderArchive(panel, tournaments);
        return;
    }
    if (catalogView === "journal") {
        renderJournal(panel, tournaments, events);
        return;
    }
    const isPlayers = catalogView === "players";
    const records = isPlayers ? players : teams;
    const heading = isPlayers ? "Игроки" : "Команды";
    const header = node("header", "overview catalog-header");
    const titleRow = node("div", "title-row");
    const addText = isPlayers ? "Добавить игрока" : "Создать команду";
    const action = isPlayers ? "create_player" : "create_team";
    const add = button(addText, "primary", () => {
        const name = field("name", isPlayers ? "Имя игрока" : "Название команды", { type: "text", maxLength: 40 });
        openEditor(addText, isPlayers ? "Добавить" : "Создать", { action }, name);
    });
    add.id = "catalog-add";
    titleRow.append(node("h1", "", heading), add);
    header.append(titleRow);
    const grid = node("div", "catalog-grid");
    const listCard = node("div", "catalog-card");
    const list = node("ul", "player-list");
    for (const record of records) {
        const item = node("li");
        const name = node("span", "player-name", record.name);
        item.append(name);
        if (!isPlayers) {
            name.append(node("span", "member-count", "Игроков: " + record.members.length));
            const roster = button("Состав", "secondary", () => {
                if (busy) return;
                openedTeam = record.id;
                renderCatalog();
                byId("catalog").querySelector(".with-roster h2").focus();
            });
            roster.setAttribute("aria-label", "Состав команды " + record.name);
            roster.setAttribute("aria-pressed", String(openedTeam === record.id));
            item.append(roster);
        }
        list.append(item);
    }
    if (list.childElementCount) listCard.append(list);
    else listCard.append(node("p", "", isPlayers ? "Игроков пока нет." : "Команд пока нет."));
    grid.append(listCard);
    const team = !isPlayers && teams.find(({ id }) => id === openedTeam);
    if (team) {
        grid.classList.add("with-roster");
        grid.append(teamRoster(team));
    }
    panel.replaceChildren(header, grid);
}
