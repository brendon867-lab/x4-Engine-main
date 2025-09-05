import { registerDetector, detectAndParse } from "./detectors.js";
import { ING_DETECTOR } from "./ing.js";

registerDetector(ING_DETECTOR);

export { detectAndParse };
