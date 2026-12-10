const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { join } = require("node:path");
const { test } = require("node:test");
const vm = require("node:vm");

const source = readFileSync(join(__dirname, "../../web/js/tournament/export.js"), "utf8");

function exportActions() {
    let download;
    let blob;
    let revoked;
    const body = {};
    const context = vm.createContext({
        document: { body: { append: (link) => { body.link = link; } } },
        node(tag) {
            assert.equal(tag, "a");
            return {
                click() { download = this.download; },
                remove() { delete body.link; }
            };
        },
        Blob,
        URL: {
            createObjectURL(value) { blob = value; return "blob:test"; },
            revokeObjectURL(value) { revoked = value; }
        },
        setTimeout(callback) { callback(); },
        groupLabel: (group) => "Группа " + String.fromCharCode(65 + group)
    });
    vm.runInContext(source, context);
    return {
        call: (name, ...args) => context[name](...args),
        async result() {
            assert.equal(revoked, "blob:test");
            assert.equal(body.link, undefined);
            return { download, bytes: Buffer.from(await blob.arrayBuffer()) };
        }
    };
}

test("CSV uses a UTF-8 BOM, semicolons and escapes quotes and formula-like text", async () => {
    const csv = exportActions();
    csv.call("downloadCsv", "test.csv", [["А;Б", 'цитата "тест"', "=1+2", -3]]);
    const { download, bytes } = await csv.result();
    assert.equal(download, "test.csv");
    assert.equal(bytes.toString("utf8"), '\uFEFF"А;Б";"цитата ""тест""";"\'=1+2";"-3"\r\n');
});

test("Match export includes group, technical result, duration and every game score", async () => {
    const csv = exportActions();
    csv.call("exportMatches", {
        id: 8,
        name: "Кубок",
        format: "groups",
        participants: ["Первый", "Второй"],
        rounds: [[{
            id: 0, group: 0, first: 0, second: 1, winner: 0, score: [2, 0], technical: true,
            time: "2030-10-10T12:00", minutes: 45, venue: "Площадка", games: []
        }, {
            id: 1, group: 0, first: 0, second: 1, winner: 0, score: [2, 1], technical: false,
            time: "", venue: "", games: [[3, 1], [1, 3], [2, 1]]
        }]]
    });
    const { download, bytes } = await csv.result();
    const text = bytes.toString("utf8");
    assert.equal(download, "tournament-8-matches.csv");
    assert.match(text, /"Группа A";"1";"Первый";"Второй";"2";"0";"Технический результат";"2030-10-10T12:00";"Площадка";"45"/);
    assert.match(text, /"3:1 \/ 1:3 \/ 2:1"/);
});
