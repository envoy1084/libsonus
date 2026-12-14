"""Exercise the v1 interchange contract apart from catalog and routing checks."""

import json
from pathlib import Path

from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[2]
schema = json.loads((root / "schemas/patch-v1.schema.json").read_text())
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

timeline = json.loads((root / "schemas/patch-v2.schema.json").read_text())
Draft202012Validator.check_schema(timeline)
events = json.loads((root / "examples/stepped-gain.sonus.json").read_text())
Draft202012Validator(timeline).validate(events)
assert not validator.is_valid({**events, "version": 1})

v3 = json.loads((root / "schemas/patch-v3.schema.json").read_text())
Draft202012Validator.check_schema(v3)
for path in (root / "examples").glob("*.sonus.json"):
    document = json.loads(path.read_text())
    if document["version"] == 3:
        Draft202012Validator(v3).validate(document)
