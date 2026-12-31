"""Optional schema validation. Pass the Octokit public schema SDL path, install graphql-core."""
import pathlib
import re
import sys
from graphql import build_schema, parse, validate

schema = build_schema(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"), assume_valid=True)
source = (pathlib.Path(__file__).resolve().parents[1] / "discussions.h").read_text(encoding="utf-8")
queries = re.findall(r'LR"\((query.*?)\)"', source, re.S)
mutations = re.findall(r'L"(mutation[^"]+)"', source)
assert len(queries) == 3 and len(mutations) == 4
for query in queries + mutations:
    errors = validate(schema, parse(query))
    if errors:
        raise ValueError(errors)
print("Validated 3 discussion queries and 4 mutations")
for filename, count in (("pulls.h",11), ("issues.h",1), ("projects.h",9)):
    source = (pathlib.Path(__file__).resolve().parents[1] / filename).read_text(encoding="utf-8")
    ops = re.findall(r'LR"\((query.*?)\)"',source,re.S) + re.findall(r'L"((?:query|mutation)[^"]+)"',source)
    print(filename, len(ops))
    assert len(ops) == count
    for op in ops:
        errors = validate(schema, parse(op))
        if errors:
            raise ValueError(errors)
