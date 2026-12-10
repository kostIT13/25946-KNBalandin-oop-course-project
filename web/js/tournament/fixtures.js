"use strict";

function editSchedule(tournament, match) {
    const contents = node("div", "launch-options");
    const time = field("time", "Дата и время", { type: "datetime-local", required: false, value: match.time });
    const venue = field("venue", "Площадка", { type: "text", required: false, maxLength: 70, value: match.venue });
    const duration = field("minutes", "Длительность, мин", { type: "number", min: 1, max: 1440, value: match.minutes });
    const override = node("label", "check-label", "Сохранить с этим пересечением");
    const confirm = node("input");
    confirm.type = "checkbox";
    override.prepend(confirm);
    override.hidden = true;
    let warning = "";
    const reset = () => {
        override.hidden = true;
        confirm.checked = false;
        warning = "";
        byId("editor-error").hidden = true;
    };
    for (const control of [time, venue, duration]) control.addEventListener("input", reset);
    contents.append(node("p", "", pairName(tournament, match)), time, venue, duration, override);
    if (match.time || match.venue) {
        const clear = button("Очистить дату и площадку", "secondary", () => {
            time.querySelector("input").value = "";
            venue.querySelector("input").value = "";
            duration.querySelector("input").value = "60";
            reset();
        });
        contents.append(clear);
    }
    openEditor("Расписание матча", "Сохранить", { action: "schedule", match: match.id }, contents);
    editing.beforeSubmit = () => ({ override: confirm.checked ? warning : "" });
    editing.onError = (message) => {
        if (!message.startsWith("Конфликт расписания:")) return;
        if (warning !== message) confirm.checked = false;
        warning = message;
        override.hidden = false;
    };
}

function localDateKey() {
    const now = new Date();
    const part = (value) => String(value).padStart(2, "0");
    return [now.getFullYear(), part(now.getMonth() + 1), part(now.getDate())].join("-") +
        "T" + part(now.getHours()) + ":" + part(now.getMinutes());
}

function matchDate(time) {
    if (!time) return "Дата не назначена";
    const [day, clock] = time.split("T");
    return day.split("-").reverse().join(".") + " · " + clock;
}

function renderSchedule(tournament) {
    const panel = byId("schedule-panel");
    const contents = node("div", "fixture-panel");
    panel.replaceChildren(contents);
    const matches = tournament.rounds.flat().filter((match) => match.score || match.winner < 0);
    if (!matches.length) {
        contents.append(node("p", "muted", "Расписание появится после формирования матчей."));
        return;
    }
    const arranged = matches.filter((match) => match.time).sort((a, b) => a.time.localeCompare(b.time));
    const now = localDateKey();
    const today = arranged.filter((match) => match.time.slice(0, 10) === now.slice(0, 10));
    const next = arranged.find((match) => !match.score && match.time >= now);
    const summary = node("div", "fixture-summary");
    const todayCard = node("div", "catalog-card");
    todayCard.append(node("h2", "", "Сегодня"));
    if (today.length) {
        const list = node("ul", "today-list");
        list.append(...today.map((match) => node("li", "",
            match.time.slice(11) + " · " + pairName(tournament, match))));
        todayCard.append(list);
    } else todayCard.append(node("p", "", "Сегодня матчей нет."));
    const nextCard = node("div", "catalog-card");
    nextCard.append(node("h2", "", "Следующий матч"));
    if (next) nextCard.append(node("p", "", pairName(tournament, next)),
        node("p", "", matchDate(next.time) + (next.venue ? " · " + next.venue : "")));
    else nextCard.append(node("p", "", "Предстоящих матчей с назначенным временем нет."));
    summary.append(todayCard, nextCard);
    contents.append(summary, node("h2", "", "Все матчи"));
    const list = node("ul", "fixture-list");
    for (const match of [...arranged, ...matches.filter((item) => !item.time)]) {
        const item = node("li");
        const info = node("div", "fixture-info");
        const title = "Матч " + (match.id + 1) + " · " + pairName(tournament, match);
        info.append(node("strong", "", title), node("span", "muted",
            matchDate(match.time) + (match.time ? " · " + match.minutes + " мин" : "") +
                (match.venue ? " · " + match.venue : "")));
        if (match.score) info.append(node("span", "", "Счёт " + resultText(match)));
        const edit = button(match.time || match.venue ? "Изменить" : "Назначить", "secondary",
            () => editSchedule(tournament, match));
        edit.setAttribute("aria-label", "Расписание матча " + (match.id + 1));
        item.append(info);
        if (!tournament.archived) item.append(edit);
        list.append(item);
    }
    contents.append(list);
}
