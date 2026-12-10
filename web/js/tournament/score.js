"use strict";

function useResultPreview(tournament, match, contents, intent, collect) {
    const impact = node("div", "score-impact");
    const list = node("ul");
    const label = node("label", "check-label", "Подтверждаю сброс этих результатов");
    const check = node("input");
    check.type = "checkbox";
    label.prepend(check);
    impact.hidden = true;
    impact.append(node("p", "", "Изменение сбросит следующие результаты:"), list, label);
    contents.append(impact);

    let revision = 0;
    let confirmation = "";
    editing.beforeSubmit = (values) => ({ ...collect(values), confirmation });
    const refresh = async () => {
        const requestId = ++revision;
        const error = byId("editor-error");
        error.hidden = true;
        editorSubmit.disabled = true;
        check.checked = false;
        check.required = false;
        impact.hidden = true;
        try {
            const values = collect(Object.fromEntries(new FormData(editorForm)));
            if (values.first === "" || values.second === "") return;
            const result = await request({ action: "preview_result", intent, id: tournament.id, match: match.id, ...values });
            if (!editor.open || !contents.isConnected || requestId !== revision) return;
            confirmation = result.confirmation;
            const affected = tournament.rounds.flat().filter((item) => result.affected.includes(item.id));
            list.replaceChildren(...affected.map((item) => node("li", "",
                pairName(tournament, item) + (item.score ? " · " + resultText(item) : " · серия начата"))));
            impact.hidden = !affected.length;
            check.required = Boolean(affected.length);
            editorSubmit.disabled = false;
        } catch (problem) {
            if (editor.open && contents.isConnected && requestId === revision) showError(error, problem);
        }
    };
    contents.addEventListener("input", (event) => {
        if (event.target !== check) refresh();
    });
    refresh();
}

function editScore(tournament, match) {
    if (tournament.bestOf > 1 && match.group < 0 && tournament.format !== "round_robin") {
        editSeries(tournament, match);
        return;
    }
    const contents = node("div", "score-editor");
    const fields = node("div", "score-fields");
    fields.append(numberField("first", tournament.participants[match.first]),
        numberField("second", tournament.participants[match.second]));
    contents.append(fields);
    if (match.score) {
        const [first, second] = fields.querySelectorAll("input");
        [first.value, second.value] = match.score;
    }
    openEditor(match.score ? "Исправить счёт" : "Счёт матча", "Сохранить",
        { action: match.score ? "correct_score" : "score", match: match.id }, contents);
    if (match.score)
        useResultPreview(tournament, match, contents, "score", ({ first, second }) => ({ first, second }));
}

function editSeries(tournament, match) {
    const contents = node("div", "launch-options");
    const required = Math.floor(tournament.bestOf / 2) + 1;
    contents.append(node("p", "muted", "До " + required + " побед. Заполняйте сыгранные игры по порядку."));
    for (let index = 0; index < tournament.bestOf; index++) {
        const pair = node("div", "score-fields");
        const title = node("strong", "", "Игра " + (index + 1));
        pair.append(
            field("first-" + index, tournament.participants[match.first], {
                type: "number", min: 0, max: 999, required: false, value: match.games[index]?.[0] ?? ""
            }),
            field("second-" + index, tournament.participants[match.second], {
                type: "number", min: 0, max: 999, required: false, value: match.games[index]?.[1] ?? ""
            })
        );
        contents.append(title, pair);
    }
    openEditor("Результаты серии", "Сохранить", { action: "series", match: match.id }, contents);
    useResultPreview(tournament, match, contents, "series", (values) => {
        const games = [];
        for (let index = 0; index < tournament.bestOf; index++) {
            const first = values["first-" + index], second = values["second-" + index];
            if (first === "" && second === "") continue;
            if (first === "" || second === "" || games.length !== index)
                throw new Error("Заполните оба поля каждой сыгранной игры по порядку.");
            games.push(first + ":" + second);
        }
        return { games: games.join(",") };
    });
}

function technicalResult(tournament, match) {
    const contents = node("div", "launch-options");
    const winner = selectField("side", "Кому присудить победу", [
        ["1", tournament.participants[match.first]], ["2", tournament.participants[match.second]]
    ]);
    if (tournament.entries[match.first].withdrawn && !tournament.entries[match.second].withdrawn)
        winner.querySelector("select").value = "2";
    contents.append(winner);
    openEditor("Технический результат", "Подтвердить", { action: "forfeit", match: match.id }, contents);
    useResultPreview(tournament, match, contents, "forfeit", ({ side }) => ({ side }));
}
