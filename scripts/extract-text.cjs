#!/usr/bin/env node
const fs = require("node:fs");
const path = require("node:path");
const { pathToFileURL } = require("node:url");

const pdfjsLib = require("pdfjs-dist/legacy/build/pdf.js");
const pdfWorker = require("pdfjs-dist/legacy/build/pdf.worker.js");
pdfjsLib.GlobalWorkerOptions.workerSrc = pdfWorker;

async function extractPlainText(data) {
  const loadingTask = pdfjsLib.getDocument({ data });
  const doc = await loadingTask.promise;
  let out = "";
  for (let p = 1; p <= doc.numPages; p++) {
    const page = await doc.getPage(p);
    const content = await page.getTextContent();
    out += content.items.map((it) => it.str || "").join(" ") + "\n";
  }
  return out;
}

(async () => {
  const pdfPath = process.argv[2];
  if (!pdfPath) {
    console.error("Usage: node scripts/extract-text.cjs <path/to/pdf>");
    process.exit(1);
  }
  const buf = fs.readFileSync(path.resolve(pdfPath));
  const text = await extractPlainText(buf);
  console.log(text);
})().catch(e => {
    console.error(e);
    process.exit(1);
});
