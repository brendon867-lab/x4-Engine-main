#!/usr/bin/env node
/* eslint-disable no-console */
const fs = require("node:fs");
const path = require("node:path");

const pdfjsLib = require("pdfjs-dist/legacy/build/pdf.js");
const pdfWorker = require("pdfjs-dist/legacy/build/pdf.worker.js");
pdfjsLib.GlobalWorkerOptions.workerSrc = pdfWorker;

async function loadDist() {
  const { pathToFileURL } = require("node:url");
  const parsers = await import(pathToFileURL(path.resolve(__dirname, "../dist/parsers/index.js")).href);
  const exporters = await import(pathToFileURL(path.resolve(__dirname, "../dist/exporters/csv.js")).href);
  return { detectAndParse: parsers.detectAndParse, toCSV: exporters.toCSV };
}

function usage() {
  console.error(`Usage:
  node scripts/parse-pdf.cjs <input.pdf> [--csv out.csv] [--pretty]

Examples:
  node scripts/parse-pdf.cjs ./sample.pdf
  node scripts/parse-pdf.cjs ./sample.pdf --pretty
  node scripts/parse-pdf.cjs ./sample.pdf --csv ./out.csv
`);
  process.exit(1);
}

(async () => {
  const args = process.argv.slice(2);
  if (!args.length) usage();

  const inPath = args[0];
  if (!inPath || !/\.pdf$/i.test(inPath)) usage();

  let csvOut = null;
  let pretty = false;
  for (let i = 1; i < args.length; i++) {
    if (args[i] === "--pretty") pretty = true;
    if (args[i] === "--csv") {
      csvOut = args[i + 1];
      i++;
    }
  }

  const buf = fs.readFileSync(path.resolve(inPath));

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

  const { detectAndParse, toCSV } = await loadDist();
  const result = await detectAndParse(buf, { extractPlainText });

  if (csvOut) {
    const rows = (result.transactions || []).map((t) => ({
      date: t.date,
      description: t.description,
      amount: t.amount,
      balanceAfter: t.balanceAfter ?? "",
    }));
  const csv = toCSV(rows);
    fs.writeFileSync(path.resolve(csvOut), csv, "utf8");
    console.error(`CSV written: ${csvOut} (${rows.length} rows)`);
  } else {
    const json = pretty ? JSON.stringify(result, null, 2) : JSON.stringify(result);
    console.log(json);
  }
})().catch((e) => {
  console.error("Error:", (e && (e.stack || e.message)) || String(e));
  process.exit(2);
});
