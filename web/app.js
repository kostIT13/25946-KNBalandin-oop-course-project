"use strict";

const byId = (id) => document.getElementById(id);
const editor = byId("editor");
const editorForm = byId("editor-form");
const editorSubmit = byId("editor-submit");
let tournaments = [];
let selected = 0;
let view = "bracket";
let editing;
let busy = false;

function node(tag, className = "", text = "") {
    const element = document.createElement(tag);
    if (className) element.className = className;
    element.textContent = text;
    return element;
}

function button(text, className, action) {
    const element = node("button", className, text);
    element.type = "button";
    element.addEventListener("click", action);
    return element;
}

function field(name, labelText, options) {
    const label = node("label", "", labelText);
    const input = node("input");
    Object.assign(input, { name, required: true, autocomplete: "off", ...options });
    label.append(input);
    return label;
}

function numberField(name, labelText) {
    return field(name, labelText, { type: "number", min: 0, max: 999, step: 1 });
}

function showError(element, error) {
    element.textContent = error.message;
    element.hidden = false;
}

async function request(fields) {
    const options = fields ? {
        method: "POST",
        headers: { "Content-Type": "application/x-tournament-form" },
        body: new URLSearchParams(fields)
    } : undefined;
    let response;
    try {
        response = await fetch("/api/tournaments", options);
    } catch {
        throw new Error("Сервер недоступен. Проверьте, запущена ли программа.");
    }
    if (!response.ok) {
        const contentType = response.headers.get("Content-Type") || "";
        const message = contentType.includes("application/json") ?
            (await response.json()).error : await response.text();
        throw new Error(message || "Не удалось выполнить запрос.");
    }
    return response.json();
}

function select(id) {
    selected = id;
    history.replaceState(null, "", "#" + (id + 1));
}

async function mutate(fields, errorElement, control, nextView) {
    if (busy) return false;
    busy = true;
    control.disabled = true;
    errorElement.hidden = true;
    try {
        const state = await request({ id: selected, ...fields });
        tournaments = state.tournaments;
        if (fields.action === "create") select(state.selected);
        if (nextView && selected === state.selected) view = nextView;
        render();
        return true;
    } catch (error) {
        showError(errorElement, error);
        return false;
    } finally {
        busy = false;
        control.disabled = false;
    }
}

function openEditor(title, submitLabel, fields, contents, nextView) {
    if (busy) return;
    editing = { fields, nextView };
    byId("editor-heading").textContent = title;
    editorSubmit.textContent = submitLabel;
    byId("editor-fields").replaceChildren(contents);
    byId("editor-error").hidden = true;
    editor.showModal();
    contents.querySelector("input")?.focus();
}

function renderNavigation() {
    const list = byId("tournament-list");
    list.replaceChildren();
    tournaments.forEach((tournament, id) => {
        const entry = button(tournament.name, "tournament-button", () => {
            if (busy) return;
            select(id);
            view = "bracket";
            render();
            list.children[id].focus();
        });
        if (id === selected) entry.setAttribute("aria-current", "true");
        list.append(entry);
    });
}

function roundName(roundsLeft) {
    return ["Финал", "Полуфинал", "Четвертьфинал", "1/8 финала", "1/16 финала"][roundsLeft];
}

function matchCard(tournament, match) {
    const slot = node("div", "match-slot");
    const card = node("article", "match");
    card.setAttribute("aria-label", "Матч " + (match.id + 1));
    const bye = match.winner >= 0 && !match.score;
    [match.first, match.second].forEach((player, index) => {
        const name = tournament.participants[player] ?? (bye ? "—" : "Ожидается");
        const row = node("div", "team");
        if (player < 0) row.classList.add("unknown");
        else if (player === match.winner) row.classList.add("winner");
        row.append(node("span", "", name), node("span", "", String(match.score?.[index] ?? "–")));
        card.append(row);
    });
    if (match.winner < 0 && match.first >= 0 && match.second >= 0) {
        const scoreButton = button("Внести счёт", "score-button", () => {
            const fields = node("div", "score-fields");
            fields.append(numberField("first", tournament.participants[match.first]),
                          numberField("second", tournament.participants[match.second]));
            openEditor("Счёт матча", "Сохранить", { action: "score", match: match.id }, fields);
        });
        scoreButton.setAttribute("aria-label", "Внести счёт матча " + (match.id + 1));
        card.append(scoreButton);
    } else {
        const status = match.score ? "Завершён" : bye ? "Проход без игры" : "Ожидает участников";
        card.append(node("div", "match-footer", status));
    }
    slot.append(card);
    return slot;
}

function renderBracket(tournament) {
    const panel = byId("bracket-panel");
    panel.replaceChildren();
    if (tournament.rounds.length) {
        const scroll = node("div", "bracket-scroll");
        const bracket = node("div", "bracket");
        tournament.rounds.forEach((matches, index) => {
            const round = node("section", "round");
            round.append(node("h3", "", roundName(tournament.rounds.length - index - 1)));
            matches.forEach((match) => round.append(matchCard(tournament, match)));
            bracket.append(round);
        });
        scroll.append(bracket);
        panel.append(scroll);
        return;
    }
    const empty = node("div", "empty");
    const enoughPlayers = tournament.participants.length >= 2;
    empty.append(node("h2", "", "Сетка ещё не сформирована"),
                 node("p", "", enoughPlayers ? "Запустите турнир, чтобы распределить участников по матчам." :
                     "Добавьте хотя бы двух участников, чтобы сформировать сетку."));
    const start = button(enoughPlayers ? "Начать турнир" : "Добавить участников", "primary", () => {
        if (enoughPlayers) {
            const message = node("p", "", "После старта список участников будет закрыт для изменений.");
            openEditor("Начать турнир?", "Начать", { action: "start" }, message);
        } else {
            setView("players");
            byId("players-panel").querySelector("input").focus();
        }
    });
    empty.append(start);
    panel.append(empty);
}

function renderPlayers(tournament) {
    const panel = byId("players-panel");
    panel.replaceChildren(node("h2", "", "Участники"));
    const started = tournament.rounds.length > 0;
    const error = node("p", "error");
    error.hidden = true;
    error.setAttribute("role", "alert");
    if (!started && tournament.participants.length < 32) {
        const form = node("form", "add-form");
        const input = field("name", "Имя участника или команды", { type: "text", maxLength: 40 });
        const submit = node("button", "primary", "Добавить");
        submit.type = "submit";
        form.append(input, submit);
        form.addEventListener("submit", async (event) => {
            event.preventDefault();
            if (await mutate({ action: "add", name: new FormData(form).get("name") }, error, submit))
                panel.querySelector("input")?.focus();
        });
        panel.append(form);
    }
    if (!started && !tournament.participants.length) panel.append(node("p", "", "Список пока пуст."));
    panel.append(error);
    const list = node("ol", "player-list");
    tournament.participants.forEach((player, index) => {
        const item = node("li");
        const rank = node("span", "player-number", String(index + 1).padStart(2, "0"));
        rank.setAttribute("aria-hidden", "true");
        item.append(rank, node("span", "player-name", player));
        if (!started) {
            const remove = button("Удалить", "secondary", async () => {
                if (await mutate({ action: "remove", name: player }, error, remove))
                    (panel.querySelectorAll("li button")[index] || panel.querySelector("input"))?.focus();
            });
            remove.setAttribute("aria-label", "Удалить участника " + player);
            item.append(remove);
        }
        list.append(item);
    });
    panel.append(list);
}

function setView(next) {
    view = next;
    for (const id of ["bracket", "players"]) {
        byId(id + "-tab").setAttribute("aria-pressed", String(id === view));
        byId(id + "-panel").hidden = id !== view;
    }
}

function render() {
    renderNavigation();
    const tournament = tournaments[selected];
    byId("overview").hidden = !tournament;
    byId("workspace").hidden = !tournament;
    byId("load-status").hidden = Boolean(tournament);
    if (!tournament) {
        byId("load-status").textContent = "Создайте турнир, чтобы добавить участников.";
        return;
    }
    byId("tournament-name").textContent = tournament.name;
    const status = tournament.champion >= 0 ? "Завершён" :
        tournament.rounds.length ? "Идёт турнир" : "Подготовка";
    byId("tournament-status").textContent = status;
    byId("player-count").textContent = tournament.participants.length;
    const played = tournament.rounds.flat().filter((match) => match.score).length;
    byId("match-count").textContent = played + " / " + Math.max(0, tournament.participants.length - 1);
    byId("champion").textContent = tournament.participants[tournament.champion] ?? "—";
    renderBracket(tournament);
    renderPlayers(tournament);
    setView(view);
}

byId("new-tournament").addEventListener("click", () => {
    const name = field("name", "Название", { type: "text", maxLength: 60 });
    openEditor("Новый турнир", "Создать", { action: "create" }, name, "players");
});
byId("bracket-tab").addEventListener("click", () => setView("bracket"));
byId("players-tab").addEventListener("click", () => setView("players"));
for (const id of ["dialog-close", "dialog-cancel"])
    byId(id).addEventListener("click", () => { if (!busy) editor.close(); });
editor.addEventListener("cancel", (event) => { if (busy) event.preventDefault(); });
editorForm.addEventListener("submit", async (event) => {
    event.preventDefault();
    const fields = { ...editing.fields, ...Object.fromEntries(new FormData(editorForm)) };
    if (await mutate(fields, byId("editor-error"), editorSubmit, editing.nextView)) {
        editor.close();
        if (fields.action === "create") byId("players-panel").querySelector("input")?.focus();
        else byId("bracket-tab").focus();
    }
});

async function load() {
    const newTournament = byId("new-tournament");
    newTournament.disabled = true;
    try {
        const state = await request();
        tournaments = state.tournaments;
        const id = Number(location.hash.slice(1)) - 1;
        selected = tournaments[id] ? id : state.selected;
        render();
    } catch (error) {
        showError(byId("load-status"), error);
    } finally {
        newTournament.disabled = false;
    }
}

load();
