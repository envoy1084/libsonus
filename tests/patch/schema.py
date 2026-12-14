"""Exercise the interchange contract apart from catalog and routing checks."""

import json
from pathlib import Path

from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[2]
schema = json.loads((root / "schemas/patch.schema.json").read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema)
tone = json.loads((root / "examples/tone.sonus.json").read_text())
validator.validate(tone)
validator.validate(
    json.loads((root / "tests/fixtures/patches/invalid-connection.json").read_text())
)
assert not validator.is_valid({**tone, "seed": 42})
assert not validator.is_valid({**tone, "seed": "01"})
assert not validator.is_valid({**tone, "nodes": [{**tone["nodes"][0], "id": "bad.id"}]})
assert not validator.is_valid({**tone, "output": "no_port"})
del tone["version"]
assert not validator.is_valid(tone)

for path in (root / "examples").glob("*.sonus.json"):
    validator.validate(json.loads(path.read_text()))
