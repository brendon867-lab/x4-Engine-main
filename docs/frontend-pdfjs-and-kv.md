Front-end PDF.js worker fix (Vite)

If you see: No "GlobalWorkerOptions.workerSrc" specified.

Use the legacy builds and set worker url:

ESM:
import * as pdfjsLib from "pdfjs-dist/legacy/build/pdf.mjs";
import workerUrl from "pdfjs-dist/legacy/build/pdf.worker.min.mjs?worker&url";
pdfjsLib.GlobalWorkerOptions.workerSrc = workerUrl;

UMD:
import * as pdfjsLib from "pdfjs-dist/legacy/build/pdf";
import workerUrl from "pdfjs-dist/legacy/build/pdf.worker.min.js?worker&url";
pdfjsLib.GlobalWorkerOptions.workerSrc = workerUrl;

Optional:
(pdfjsLib as any).GlobalWorkerOptions.disableWorker = false;

/_spark/kv/* 404s

Either run the expected KV server (set base via env like VITE_KV_BASE_URL) or implement getOrSetKey fallback to create on 404.

async function getOrSetKey(key: string, def: any) {
  const res = await fetch(`${BASE}/_spark/kv/${key}`);
  if (res.status === 404) {
    await fetch(`${BASE}/_spark/kv/${key}`, {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(def),
    });
    return def;
  }
  if (!res.ok) throw new Error(`KV error: ${res.statusText}`);
  return await res.json();
}
