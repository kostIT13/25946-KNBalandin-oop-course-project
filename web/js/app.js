"use strict";

const byId = (id) => document.getElementById(id);
const editor = byId("editor");
const editorForm = byId("editor-form");
const editorSubmit = byId("editor-submit");
let tournaments = [];
let players = [];
let teams = [];
let events = [];
let selected = 0;
let view = "bracket";
let catalogView = null;
let openedTeam = 0;
let editing;
let busy = false;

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
    catalogView = null;
    history.replaceState(null, "", "#" + id);
}

function setCatalog(kind) {
    if (busy) return;
    catalogView = kind;
    history.replaceState(null, "", "#" + kind);
    render();
}

function useState(state) {
    tournaments = state.tournaments;
    players = state.players;
    teams = state.teams;
    events = state.events;
}

async function mutate(fields, errorElement, control, nextView) {
    if (busy) return false;
    busy = true;
    control.disabled = true;
    errorElement.hidden = true;
    try {
        const state = await request({ id: selected, actor: localStorage.getItem("tournament-author") || "", ...fields });
        useState(state);
        if (fields.action === "create" || fields.action === "copy") select(state.selected);
        if (fields.action === "archive") setArchiveLocation();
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
    editorSubmit.disabled = false;
    editor.showModal();
    byId("editor-fields").querySelector("input")?.focus();
}

function renderNavigation() {
    const list = byId("tournament-list");
    list.replaceChildren();
    tournaments.filter((tournament) => !tournament.archived).forEach((tournament, index) => {
        const entry = button(tournament.name, "tournament-button", () => {
            if (busy) return;
            select(tournament.id);
            view = "bracket";
            render();
            list.children[index].focus();
        });
        if (!catalogView && tournament.id === selected) entry.setAttribute("aria-current", "true");
        list.append(entry);
    });
    for (const kind of ["players", "teams", "stats", "archive", "journal"]) {
        const entry = byId("catalog-" + kind);
        if (catalogView === kind) entry.setAttribute("aria-current", "true");
        else entry.removeAttribute("aria-current");
    }
}

function setView(next) {
    view = next;
    for (const id of ["bracket", "players", "schedule"]) {
        byId(id + "-tab").setAttribute("aria-pressed", String(id === view));
        byId(id + "-panel").hidden = id !== view;
    }
}

function render() {
    renderNavigation();
    const tournament = !catalogView && tournaments.find(({ id }) => id === selected);
    byId("overview").hidden = !tournament;
    byId("workspace").hidden = !tournament;
    byId("catalog").hidden = !catalogView;
    byId("load-status").hidden = Boolean(tournament || catalogView);
    if (catalogView) {
        renderCatalog();
        return;
    }
    if (!tournament) {
        byId("load-status").textContent = "Создайте турнир, чтобы добавить участников.";
        return;
    }
    byId("tournament-name").textContent = tournament.name;
    const category = tournament.kind === "team" ? "Командный" : tournament.kind === "player" ? "Личный" : "";
    const format = { round_robin: "Круговой", knockout: "На выбывание", groups: "Группы и плей-офф" }[tournament.format];
    byId("tournament-format").textContent = [category, format].filter(Boolean).join(" · ");
    const status = tournament.archived ? "В архиве" : tournament.finished ? "Завершён" :
        tournament.rounds.length ? "Идёт турнир" : "Подготовка";
    byId("tournament-status").textContent = status;
    tournamentActions(tournament);
    byId("player-count").textContent = tournament.participants.length;
    const played = tournament.rounds.flat().filter((match) => match.score).length;
    const total = expectedMatches(tournament);
    byId("match-count").textContent = played + " / " + total;
    const winners = tournament.finished ? tournament.standings.filter((row) => row.place === 1)
        .map((row) => tournament.participants[row.participant]) : [];
    byId("champion").textContent = winners.join(", ") || "—";
    byId("bracket-tab").textContent = { round_robin: "Таблица и матчи", knockout: "Турнирная сетка", groups: "Группы и плей-офф" }[tournament.format];
    byId("exports").replaceChildren(
        button("Итоги CSV", "secondary", () => exportStandings(tournament)),
        button("Матчи CSV", "secondary", () => exportMatches(tournament)));
    byId("exports").hidden = !tournament.rounds.length;
    renderBracket(tournament);
    renderPlayers(tournament);
    renderSchedule(tournament);
    setView(view);
}

byId("new-tournament").addEventListener("click", () => {
    openEditor("Новый турнир", "Создать", { action: "create" }, tournamentSettings(), "players");
});
byId("catalog-players").addEventListener("click", () => setCatalog("players"));
byId("catalog-teams").addEventListener("click", () => setCatalog("teams"));
byId("catalog-stats").addEventListener("click", () => setCatalog("stats"));
byId("catalog-archive").addEventListener("click", () => setCatalog("archive"));
byId("catalog-journal").addEventListener("click", () => setCatalog("journal"));
byId("bracket-tab").addEventListener("click", () => setView("bracket"));
byId("players-tab").addEventListener("click", () => setView("players"));
byId("schedule-tab").addEventListener("click", () => setView("schedule"));
for (const id of ["dialog-close", "dialog-cancel"])
    byId(id).addEventListener("click", () => { if (!busy) editor.close(); });
editor.addEventListener("cancel", (event) => { if (busy) event.preventDefault(); });
editorForm.addEventListener("submit", async (event) => {
    event.preventDefault();
    const fields = { ...editing.fields, ...Object.fromEntries(new FormData(editorForm)) };
    if (editing.beforeSubmit) Object.assign(fields, editing.beforeSubmit(fields));
    if (await mutate(fields, byId("editor-error"), editorSubmit, editing.nextView)) {
        editor.close();
        if (fields.action === "create" || fields.action === "copy") byId("players-panel").querySelector("input")?.focus();
        else if (catalogView) (byId("catalog-add") || byId("catalog-" + catalogView))?.focus();
        else byId(view + "-tab").focus();
    } else editing.onError?.(byId("editor-error").textContent);
});

async function load() {
    const newTournament = byId("new-tournament");
    newTournament.disabled = true;
    try {
        const state = await request();
        useState(state);
        const section = location.hash.slice(1);
        const id = Number(section);
        selected = tournaments.some((tournament) => tournament.id === id) ? id : state.selected;
        if (["players", "teams", "stats", "archive", "journal"].includes(section)) catalogView = section;
        render();
    } catch (error) {
        showError(byId("load-status"), error);
    } finally {
        newTournament.disabled = false;
    }
}

load();
