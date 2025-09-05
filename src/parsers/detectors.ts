// Use a broad parse result type to avoid circular references here.
export type ParseResult = any;

export interface BankDetector {
  id: string;
  matches: (plainText: string) => boolean;
  parse: (input: string | Uint8Array | ArrayBuffer) => Promise<ParseResult>;
}

const DETECTORS: BankDetector[] = [];
export function registerDetector(det: BankDetector) {
  DETECTORS.push(det);
}

export async function detectAndParse(
  input: string | Uint8Array | ArrayBuffer,
  opts: { plainText?: string; extractPlainText?: (i: string | Uint8Array | ArrayBuffer) => Promise<string> }
): Promise<ParseResult> {
  const ensurePlain = async () =>
    opts.plainText ?? (opts.extractPlainText ? await opts.extractPlainText(input) : "");

  const plain = await ensurePlain();

  for (const d of DETECTORS) {
    if (d.matches(plain)) return d.parse(input);
  }
  if (DETECTORS.length) return DETECTORS[0].parse(input);
  throw new Error("No bank detectors registered.");
}
