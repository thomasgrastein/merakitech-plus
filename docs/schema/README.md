# Meraki+ shot record reference

[Shot schema](merakiplus-shot-v1.schema.json) uses [JSON Schema Draft 2020-12](https://json-schema.org/draft/2020-12).
The [integration design](../integrations.md#56-shot--one-record-per-finished-brew-retained-also-stored-in-the-journal)
defines units, provenance and measurement quality. Use the same schema for the local JSONL record, MQTT
payload and HTTPS body. A summary retains the same shot ID and omits the curve.

| Synthetic reference | What it exercises |
|---|---|
| [Normal shot](examples/shot-normal.json) | 28.4 s brew, 38.8 g at stop, 40.1 g after the follow-up, a weight curve and a partially filled tasting entry. |
| [Fast shot](examples/shot-fast.json) | 14.8 s brew and 40.0 g settled. The `short` classification retains the record and `tasting: null` preserves an unrated shot. |
| [Cup removed](examples/shot-cup-removed.json) | 38.8 g at stop and a 39.5 g peak before the cup lift. The brew capture is complete and the yield is unsettled. |

The schema accepts additive keys. Newly recorded shots should include a stable `client_shot_id`. Older
MQTT prototype records may lack that field and may use `completion_reason: "other"`, which readers
interpret as unknown. Use `completion_reason_source` to distinguish a confirmed stop from an inference.

Enable format checking for UUIDs and dates in the validator. JSON Schema checks field types and structure.
Consumers also check that the parallel curve arrays have the same number of samples, the time bounds in a
goal are in order, and any timing or measurements used for a recommendation have known provenance.

With the optional Python `jsonschema` tool in a local environment, run from the repository root.

```sh
python3 - <<'PY'
import json
from pathlib import Path
from jsonschema import Draft202012Validator, FormatChecker

root = Path("docs/schema")
schema = json.loads((root / "merakiplus-shot-v1.schema.json").read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema, format_checker=FormatChecker())
for path in sorted((root / "examples").glob("shot-*.json")):
    validator.validate(json.loads(path.read_text()))
    print(path)
PY
```
