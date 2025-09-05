import { BankDetector } from "./detectors.js";
import { parseOrangeEverydayPDF } from "./parser.js";

export const ING_DETECTOR: BankDetector = {
  id: "ing-orange-everyday-au",
  matches(plain: string) {
    return /Orange Everyday/i.test(plain) && /Statement number:/i.test(plain);
  },
  async parse(input: string | Uint8Array | ArrayBuffer) {
    return parseOrangeEverydayPDF(input);
  },
};
