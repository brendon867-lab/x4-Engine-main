Node CLI: Parse Bank PDFs

- CLI: `scripts/parse-pdf.cjs`
- Build TS: `npm run build`
- Run JSON:
  - `node scripts/parse-pdf.cjs ./sample.pdf > out.json`
- Run CSV:
  - `node scripts/parse-pdf.cjs ./sample.pdf --csv out.csv`

Detectors
- Minimal framework in `src/parsers/detectors.ts`
- ING detector in `src/parsers/ing.ts`
- Register via `src/parsers/index.ts`

CSV Export
- `src/exporters/csv.ts` with `toCSV(rows)`

Front-end PDF.js worker & KV notes
- See `docs/frontend-pdfjs-and-kv.md`
