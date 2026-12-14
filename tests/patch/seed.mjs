import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const source = new URL("../../examples/tone.sonus.json", import.meta.url);
const patch = JSON.parse(readFileSync(source, "utf8"));
const { seed } = JSON.parse(JSON.stringify(patch));
assert.equal(typeof seed, "string");
assert.equal(BigInt(seed), 18446744073709551615n);
