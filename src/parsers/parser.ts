// Placeholder for the actual ING Orange Everyday PDF parser.
// Replace with your real implementation if it already exists elsewhere in the repo.
export async function parseOrangeEverydayPDF(input: string | Uint8Array | ArrayBuffer): Promise<any> {
  // Minimal shape expected by CLI when exporting CSV
  return {
    account: "ING Orange Everyday (stub)",
    transactions: [],
    meta: { bytes: typeof input === "string" ? 0 : (input as Uint8Array).byteLength ?? 0 },
  };
}
