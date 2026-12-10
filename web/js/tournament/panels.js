"use strict";

function roundName(roundsLeft) {
    return ["Финал", "Полуфинал", "Четвертьфинал", "1/8 финала", "1/16 финала"][roundsLeft];
}

function matchCard(tournament, match) {
    const slot = node("div", "match-slot");
    const card = node("article", "match");
    card.setAttribute("aria-label", "Матч " + (match.id + 1));
    const bye = match.winner >= 0 && !match.score;
    [match.first, match.second].forEach((player, index) => {
        const name = (tournament.participants[player] ?? (bye ? "—" : "Ожидается")) +
            (tournament.entries[player]?.withdrawn ? " · снят" : "");
        const row = node("div", "team");
        if (player < 0) row.classList.add("unknown");
        else if (player === match.winner) row.classList.add("winner");
        row.append(node("span", "", name), node("span", "", String(match.score?.[index] ?? "–")));
        card.append(row);
    });
    if (!match.score && match.first >= 0 && match.second >= 0) {
        const title = match.games.length ? "Продолжить серию" : "Внести счёт";
        const scoreButton = button(title, "score-button", () => editScore(tournament, match));
        scoreButton.setAttribute("aria-label", "Внести счёт матча " + (match.id + 1));
        card.append(scoreButton);
    } else {
        const status = match.technical ? "Технический результат" : match.score ? "Завершён" :
            bye ? "Проход без игры" : "Ожидает участников";
        card.append(node("div", "match-footer", status));
    }
    if (match.score && !tournament.archived) {
        const edit = button("Исправить счёт", "result-button", () => editScore(tournament, match));
        edit.setAttribute("aria-label", "Исправить счёт матча " + (match.id + 1));
        card.append(edit);
    }
    if (match.games.length)
        card.append(node("div", "match-footer", "Игры: " + match.games.map((game) => game.join(":")).join(" · ")));
    if (!tournament.archived && match.first >= 0 && match.second >= 0 && (!match.score || match.technical)) {
        const technical = button("Технический результат", "result-button", () => technicalResult(tournament, match));
        technical.setAttribute("aria-label", "Технический результат матча " + (match.id + 1));
        card.append(technical);
    }
    slot.append(card);
    return slot;
}

function renderBracket(tournament) {
    const panel = byId("bracket-panel");
    panel.replaceChildren();
    if (tournament.rounds.length) {
        if (tournament.format === "round_robin") {
            panel.append(roundRobin(tournament));
            return;
        }
        if (tournament.format === "groups") panel.append(groupStage(tournament));
        else panel.append(playoffGrid(tournament, tournament.rounds));
        return;
    }
    const empty = node("div", "empty");
    const minimum = tournament.groupCount ? tournament.groupCount * 2 : 2;
    const enoughPlayers = tournament.participants.length >= minimum;
    empty.append(node("h2", "", "Сетка ещё не сформирована"),
                 node("p", "", enoughPlayers ? "Запустите турнир, чтобы распределить участников по матчам." :
                     "Чтобы сформировать матчи, нужно участников: " + minimum + "."));
    const start = button(enoughPlayers ? "Начать турнир" : "Добавить участников", "primary", () => {
        if (enoughPlayers) {
            const contents = node("div", "launch-options");
            const choices = [["ordered", "По порядку списка"], ["random", "Случайная жеребьёвка"]];
            if (tournament.format !== "round_robin") choices.push(["seeded", "Посев по порядку списка"]);
            contents.append(selectField("draw", "Распределение участников", choices),
                node("p", "", "После старта состав участников будет закрыт для изменений."));
            if (tournament.format !== "round_robin")
                contents.append(node("p", "", "Для посева поднимите фаворитов в начало списка участников."));
            openEditor("Начать турнир?", "Начать", { action: "start" }, contents);
        } else {
            setView("players");
            byId("players-panel").querySelector("input")?.focus();
        }
    });
    empty.append(start);
    panel.append(empty);
}

function playoffGrid(tournament, rounds) {
    const scroll = node("div", "bracket-scroll");
    const bracket = node("div", "bracket");
    rounds.forEach((matches, index) => {
        const round = node("section", "round");
        round.append(node("h3", "", roundName(rounds.length - index - 1)));
        matches.forEach((match) => round.append(matchCard(tournament, match)));
        bracket.append(round);
    });
    scroll.append(bracket);
    return scroll;
}

function availableEntries(tournament) {
    const choices = [];
    if (tournament.kind !== "team")
        for (const player of players) choices.push(["player:" + player.id, player.name, "Игрок"]);
    if (tournament.kind !== "player")
        for (const team of teams) choices.push(["team:" + team.id, team.name, "Команда"]);
    return choices.filter(([, name]) => !tournament.participants.includes(name))
        .map(([value, name, type]) => [value, tournament.kind === "legacy" ? name + " · " + type : name]);
}

function renderPlayers(tournament) {
    const panel = byId("players-panel");
    panel.replaceChildren(node("h2", "", "Участники"));
    const started = tournament.rounds.length > 0;
    const error = node("p", "error");
    error.hidden = true;
    error.setAttribute("role", "alert");
    const choices = !started ? availableEntries(tournament) : [];
    if (!started && tournament.participants.length < 32) {
        if (choices.length) {
            const picker = selectField("entry", "Из справочника", choices, "Выберите участника");
            const enrollForm = actionForm(picker, "Заявить", async (data, submit) => {
                const [kind, entry] = data.get("entry").split(":");
                if (await mutate({ action: "enroll", kind, entry }, error, submit))
                    (panel.querySelector(".entry-form select") || panel.querySelector(".add-form input"))?.focus();
            }, "add-form entry-form");
            panel.append(enrollForm);
        }
        const name = tournament.kind === "player" ? "Имя нового игрока" :
            tournament.kind === "team" ? "Название новой команды" : "Имя участника или команды";
        const input = field("name", name, { type: "text", maxLength: 40 });
        const text = tournament.kind === "legacy" ? "Добавить" : "Создать и заявить";
        const form = actionForm(input, text, async (data, submit) => {
            if (await mutate({ action: "add", name: data.get("name") }, error, submit))
                panel.querySelector("input")?.focus();
        });
        panel.append(form);
    }
    if (!started && !tournament.participants.length) panel.append(node("p", "", "Список пока пуст."));
    if (!started && tournament.format !== "round_robin" && tournament.participants.length >= 2)
        panel.append(node("p", "", "Для посева расставьте участников стрелками сверху вниз, начиная с фаворитов."));
    panel.append(error);
    const list = node("ol", "player-list");
    tournament.participants.forEach((player, index) => {
        const item = node("li");
        const rank = node("span", "player-number", String(index + 1).padStart(2, "0"));
        rank.setAttribute("aria-hidden", "true");
        const name = node("span", "player-name", player);
        if (tournament.entries[index].withdrawn) name.append(node("span", "member-count", "Снят с турнира"));
        item.append(rank, name);
        if (!started) {
            if (tournament.format !== "round_robin" && tournament.participants.length >= 2) {
                for (const [direction, arrow, label] of [[-1, "↑", "Поднять"], [1, "↓", "Опустить"]]) {
                    const move = button(arrow, "secondary move-button", async () => {
                        if (await mutate({ action: "move", name: player, direction }, error, move)) {
                            const row = panel.querySelectorAll("li")[index + direction];
                            const [up, down] = row.querySelectorAll(".move-button");
                            const target = direction === -1 ? up : down;
                            (target.disabled ? row.querySelector(".move-button:not(:disabled)") : target)?.focus();
                        }
                    });
                    move.disabled = index + direction < 0 || index + direction >= tournament.participants.length;
                    move.setAttribute("aria-label", label + " участника " + player);
                    item.append(move);
                }
            }
            const remove = button("Удалить", "secondary", async () => {
                if (await mutate({ action: "remove", name: player }, error, remove))
                    (panel.querySelectorAll("li button")[index] || panel.querySelector("input"))?.focus();
            });
            remove.setAttribute("aria-label", "Удалить участника " + player);
            item.append(remove);
            if (choices.length) item.append(button("Заменить", "secondary", () => replaceEntry(player, choices)));
        } else if (!tournament.finished && !tournament.entries[index].withdrawn) {
            item.append(button("Снять", "secondary", () => openEditor("Снять участника?", "Снять",
                { action: "withdraw", name: player }, node("p", "",
                    player + " останется в истории турнира. Для оставшихся матчей при необходимости укажите технический результат."))));
        }
        list.append(item);
    });
    panel.append(list);
}
