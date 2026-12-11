// Execute the production exporter and return its browser download as JSON.
const { readFileSync, writeFileSync } = require("node:fs");
const { join } = require("node:path");
const vm = require("node:vm");

async function main() {
    const [input, output] = process.argv.slice(2);
    const { method, arguments: args } = JSON.parse(readFileSync(input, "utf8"));
    let download;
    let blob;
    let revoked;
    let attached = false;
    const scope = vm.createContext({
        document: { body: { append() { attached = true; } } },
        node() {
            return {
                click() { download = this.download; },
                remove() { attached = false; }
            };
        },
        Blob,
        URL: {
            createObjectURL(value) { blob = value; return "blob:test"; },
            revokeObjectURL(value) { revoked = value; }
        },
        setTimeout(callback) { callback(); }
    });
    for (const name of ["panels.js", "operations.js", "export.js"]) {
        const path = join(__dirname, "../../web/js/tournament", name);
        vm.runInContext(readFileSync(path, "utf8"), scope, { filename: path });
    }
    scope[method](...args);
    const bytes = Buffer.from(await blob.arrayBuffer());
    writeFileSync(output, JSON.stringify({
        download, revoked, attached, bytes: bytes.toString("utf8")
    }), "utf8");
}

main().catch((error) => {
    console.error(error);
    process.exitCode = 1;
});
