#!/usr/bin/env node
const path = require('node:path');
const { pathToFileURL } = require('node:url');

(async () => {
  const parsers = await import(pathToFileURL(path.resolve(__dirname, '../dist/parsers/index.js')).href);
  // Simulate extracted plain text for an ING Orange Everyday statement
  const samplePlain = `Orange Everyday\nStatement number: 0316594097\nAccount summary`;
  const result = await parsers.detectAndParse(Buffer.from([]), { plainText: samplePlain });
  console.log('Detect+Parse result (stub):', JSON.stringify(result, null, 2));
})();
