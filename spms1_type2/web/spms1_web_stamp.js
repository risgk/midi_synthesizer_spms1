// SPMS-1 (type-2) Web: marks the files that the editor loads ("spms1_web_synth.js" and "spms1_web_script.js") with what
// is in them, as "spms1_web_synth.js?v=0123abcd", so that a Web browser does not go on with an older one that it kept
//
//   node spms1_web_stamp.js [--check] [EDITOR]
//
// EDITOR: "../spms1_editor.html" if omitted; the files are those beside it, and one that is not there gets no mark.
// The build scripts run this, and the workflow, as it commits the files. --check: writes nothing, and fails if a mark is not right
"use strict";

const fs = require("fs");
const path = require("path");
const crypto = require("crypto");

function stamp(editor, check) {
  const before = fs.readFileSync(editor, "utf8");
  const marks = [];
  const after = before.replace(/(\bsrc ?= ?["'])(spms1_web_(?:synth|script)(?:_dev)?\.js)(?:\?v=\w*)?(?=["'])/g, (all, start, name) => {
    const file = path.join(path.dirname(editor), name);
    const mark = fs.existsSync(file) ? "?v=" + crypto.createHash("sha256").update(fs.readFileSync(file)).digest("hex").slice(0, 8) : "";
    marks.push(name + mark);
    return start + name + mark;
  });
  if (marks.length !== 2) throw new Error(editor + ": two files to mark were expected, not " + marks.length);
  if (check && after !== before) throw new Error(editor + ": the marks are not those of the files: run web/spms1_web_stamp.js");
  if (after !== before) fs.writeFileSync(editor, after);
  console.log((check ? "Right: " : "Marked: ") + marks.join(", "));
}

module.exports = stamp;

if (require.main === module) {
  const args = process.argv.slice(2);
  const check = args.includes("--check");
  stamp(path.resolve(args.find((arg) => arg !== "--check") || path.join(__dirname, "..", "spms1_editor.html")), check);
}
