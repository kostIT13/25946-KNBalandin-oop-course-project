"use strict";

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

function selectField(name, labelText, options, placeholder) {
    const label = node("label", "", labelText);
    const select = node("select");
    select.name = name;
    select.required = true;
    if (placeholder) {
        const prompt = new Option(placeholder, "", true, true);
        prompt.disabled = true;
        select.append(prompt);
    }
    for (const [value, text] of options) select.append(new Option(text, value));
    label.append(select);
    return label;
}

function actionForm(label, text, action, className = "add-form") {
    const form = node("form", className);
    const submit = node("button", "primary", text);
    submit.type = "submit";
    form.append(label, submit);
    form.addEventListener("submit", (event) => {
        event.preventDefault();
        action(new FormData(form), submit);
    });
    return form;
}

function showError(element, error) {
    element.textContent = error.message;
    element.hidden = false;
}

function pairName(tournament, match) {
    const name = (id) => tournament.participants[id] ?? "Участник определится";
    return name(match.first) + " — " + name(match.second);
}

function resultText(match) {
    return match.score ? match.score.join(" : ") : "";
}

function dataTable(headers, rows, label) {
    const scroll = node("div", "table-scroll");
    const table = node("table", "data-table");
    table.setAttribute("aria-label", label);
    const headings = table.createTHead().insertRow();
    for (const name of headers) {
        const heading = node("th", "", name);
        heading.scope = "col";
        headings.append(heading);
    }
    const body = table.createTBody();
    for (const values of rows) {
        const row = body.insertRow();
        for (const value of values) row.insertCell().textContent = value;
    }
    scroll.append(table);
    return scroll;
}
