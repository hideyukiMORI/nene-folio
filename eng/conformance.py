"""Repository conformance checks for NeNe Folio; Python standard library only (Issue #1)."""

from __future__ import annotations

import argparse
import datetime
import hashlib
import json
import re
import subprocess
from dataclasses import dataclass
from pathlib import Path

RULE_ID = r"(?:ARC|C|QLT|CNF|GIT)-\d{3}"


@dataclass(frozen=True)
class Finding:
    rule: str
    path: str
    detail: str

    def __str__(self) -> str:
        return f"{self.rule}: {self.path}: {self.detail}"


def inventory(root: Path) -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=root, check=True, capture_output=True,
    )
    return sorted({Path(p) for p in result.stdout.decode("utf-8").split("\0") if p and (root / p).is_file()})


def c_code(text: str) -> str:
    # Preserve newlines while masking comments and quoted strings/characters.
    pattern = r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    return re.sub(pattern, lambda m: re.sub(r"[^\n]", " ", m.group()), text, flags=re.S)


def top_level_types(code: str) -> list[str]:
    """Names of struct/enum/union definitions and typedef names at brace depth 0."""
    names = []
    depth = 0
    typedef_pending = False
    token = r"\btypedef\b|\b(?:struct|enum|union)\s*([A-Za-z_]\w*)?\s*(?::[^;{}]+)?\{|\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)?;|[{}]"
    for match in re.finditer(token, code):
        text = match[0]
        if text == "typedef":
            typedef_pending = depth == 0
        elif text == "{":
            depth += 1
        elif text == "}":
            depth = max(0, depth - 1)
            if depth == 0 and typedef_pending:
                tail = re.match(r"\s*([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)?;", code[match.end():])
                if tail:
                    names.append(tail[1])
                    typedef_pending = False
        elif match[1] is not None or text.rstrip().endswith("{"):
            if depth == 0 and match[1]:
                names.append(match[1])
            depth += 1
        elif match[2] and depth == 0 and typedef_pending:
            names.append(match[2])
            typedef_pending = False
        elif text.endswith(";") and depth == 0:
            typedef_pending = False
    return names


def external_functions(code: str) -> list[str]:
    """Names of non-static function definitions at brace depth 0."""
    names = []
    depth = 0
    token = r"^[ \t]*((?:[A-Za-z_][\w\s\*]*?)\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*\{)|[{}]"
    for match in re.finditer(token, code, re.M):
        text = match[0]
        if text == "{":
            depth += 1
        elif text == "}":
            depth = max(0, depth - 1)
        else:
            head = match[1]
            if depth == 0 and not re.match(r"\s*static\b", head) and not re.search(r"\b(?:if|for|while|switch|return)\b", head):
                names.append(match[2])
            depth += 1
    return names


def generic_name(name: str, suffixes: list[str]) -> bool:
    folded = name.lower().replace("_", "")
    return any(folded.endswith(suffix) for suffix in suffixes)


def call_arguments(code: str, at: int) -> str:
    """The text between the parenthesis at code[at] and its partner; code has strings masked."""
    depth = 0
    for index in range(at, len(code)):
        if code[index] == "(":
            depth += 1
        elif code[index] == ")":
            depth -= 1
            if depth == 0:
                return code[at + 1:index]
    return code[at + 1:]


def aborting_call_checks(path: str, code: str, settings: dict) -> list[Finding]:
    """No CRT call that ends the process when the destination is too small (CNF-013).

    The forbidden names have no truncating form, so the name itself is refused. The truncating
    names are allowed only as a call whose arguments carry the marker that asks for truncation.
    """
    findings = []
    forbidden, truncating = set(settings["forbidden"]), set(settings["truncating"])
    marker = r"\b" + re.escape(settings["marker"]) + r"\b"
    for match in re.finditer(r"\b[A-Za-z_]\w*\b", code):
        name = match[0]
        if name not in forbidden and name not in truncating:
            continue
        number = code.count("\n", 0, match.start()) + 1
        if name in forbidden:
            findings.append(Finding("CNF-013", path, f"line {number}: {name} ends the process when the destination is too small"))
            continue
        call = re.match(r"\s*\(", code[match.end():])
        if not call or not re.search(marker, call_arguments(code, match.end() + call.end() - 1)):
            findings.append(Finding("CNF-013", path, f"line {number}: {name} needs {settings['marker']} among its arguments"))
    return findings


def abi_suppression_valid(type_name: str, comment: str, code: str, rules: dict) -> bool:
    """ADR 0124: an OS-typed callback may drop only the size check; the alias check keeps its line and nesting limits.

    The type must be listed and used as an identifier in the file's code, so the compiler checks the
    function's signature against the OS type (a typed variable or a vtable initialised with the function).
    """
    settings = rules["abiCallbacks"]
    exact = re.fullmatch(r"//\s*NOLINTNEXTLINE\(" + re.escape(settings["check"]) + r"\)\s*", comment)
    used = re.search(r"\b" + re.escape(type_name) + r"\b", code)
    return type_name in settings["types"] and bool(exact) and bool(used)


def tidy_alias_checks(root: Path, rules: dict) -> list[Finding]:
    """ADR 0124: the alias check enforces the primary's line and nesting limits and no parameter limit."""
    settings = rules["abiCallbacks"]
    path = root / ".clang-tidy"
    text = path.read_text(encoding="utf-8") if path.is_file() else ""
    checks = re.search(r"^Checks:\s*'([^']*)'", text, re.M)
    options = dict(re.findall(r"^\s+([\w.-]+):\s*'?([^'\n]*?)'?\s*$", text, re.M))
    primary, alias = settings["check"], settings["alias"]
    problems = []
    if not checks or alias not in checks[1].split(","):
        problems.append(f"{alias} is not enabled")
    for name in settings["keptOptions"]:
        expected = options.get(f"{primary}.{name}")
        if expected is None or options.get(f"{alias}.{name}") != expected:
            problems.append(f"{alias}.{name} must equal {primary}.{name}")
    if options.get(f"{alias}.ParameterThreshold") != "none":
        problems.append(f"{alias}.ParameterThreshold must be none")
    return [Finding("CNF-003", ".clang-tidy", problem) for problem in problems]


def source_checks(path: str, text: str, rules: dict, waivers: dict) -> list[Finding]:
    findings = []
    code = c_code(text.replace("\\\n", ""))
    production = path.startswith("src/")
    stem = Path(path).stem
    if production:
        for part in Path(path).parts:
            if part.lower() in rules["moduleNames"]:
                findings.append(Finding("CNF-001", path, f"forbidden module name {part}"))
        for name in top_level_types(code):
            if generic_name(name, rules["typeSuffixes"]):
                findings.append(Finding("CNF-001", path, f"forbidden type name {name}"))
        definitions = top_level_types(code)
        if len(set(definitions)) > 1:
            findings.append(Finding("CNF-002", path, "multiple top-level type definitions"))
        if definitions and definitions[0] != stem:
            findings.append(Finding("CNF-002", path, f"filename does not match {definitions[0]}"))
        if not path.startswith("src/app/"):
            for function in external_functions(code):
                if not function.startswith(stem + "_"):
                    findings.append(Finding("CNF-002", path, f"external function {function} lacks the {stem}_ prefix"))
    if path.startswith(tuple(rules["abortingCalls"]["roots"])):
        findings.extend(aborting_call_checks(path, c_code(text), rules["abortingCalls"]))
    if not path.startswith("src/adapters/win32/"):
        identifiers = set(re.findall(r"\b[A-Za-z_]\w*\b", code))
        banned = identifiers.intersection(rules["nondeterministicNames"])
        if banned:
            findings.append(Finding("ARC-007", path, "forbidden input API: " + ", ".join(sorted(banned))))
    if path.startswith(("src/core/", "src/application/")):
        includes = re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', text, re.M)
        for include in includes:
            if Path(include).name in rules["platformHeaders"]:
                findings.append(Finding("ARC-003", path, f"platform header {include}"))
    raw_lines = text.splitlines()
    code_lines = c_code(text).splitlines()
    for number, line in enumerate(raw_lines, 1):
        code_line = code_lines[number - 1] if number <= len(code_lines) else ""
        comment = line[line.index("//"):] if "//" in line else ""
        if re.search(rules["suppressionPragmaPattern"], code_line) or re.search(rules["broadSuppressionPattern"], comment):
            findings.append(Finding("CNF-003", path, f"line {number}: broad suppression is forbidden"))
        if rules["lineSuppressionToken"] in comment:
            previous = raw_lines[number - 2] if number > 1 else ""
            abi = re.fullmatch(r"\s*// ABI: (\w+)\s*", previous)
            if abi:
                if not abi_suppression_valid(abi[1], comment, code, rules):
                    findings.append(Finding("CNF-003", path, f"line {number}: ABI suppression must name a listed callback type used in this file and suppress only {rules['abiCallbacks']['check']}"))
                continue
            match = re.fullmatch(r"\s*// Waiver: (WVR-\d{4})\s*", previous)
            waiver = waivers.get(match[1]) if match else None
            if not waiver or not re.search(rules["lineSuppressionPattern"], line) or waiver["scope"].split("#")[0] != path:
                findings.append(Finding("CNF-003", path, f"line {number}: missing valid, scoped waiver"))
    return findings


def enumeration_values(code: str, prefix: str) -> list[str]:
    """Names declared inside the first enumeration body, in order and without repeats."""
    body = re.search(r"\benum\s+\w+[^{;]*\{(.*?)\}", code, re.S)
    if not body:
        return []
    return list(dict.fromkeys(re.findall(r"\b" + re.escape(prefix) + r"\w+\b", body[1])))


def string_literals(text: str):
    """(line, prefix, body) for every string literal; comments and character literals are skipped.

    c_code() masks strings together with comments, so the catalog check needs its own scan:
    one pass whose comment and character alternatives come first, leaving only real strings.
    """
    pattern = r"//[^\n]*|/\*.*?\*/|'(?:\\.|[^'\\])*'|(u8|u|U|L)?\"((?:\\.|[^\"\\])*)\""
    for match in re.finditer(pattern, text, re.S):
        if match[2] is None:
            continue
        yield text.count("\n", 0, match.start()) + 1, match[1] or "", match[2]


def escaped_letters(body: str) -> set[str]:
    """The letters that introduce escape sequences, so `\\\\UNC` is a backslash and not \\U."""
    letters, index = set(), 0
    while index < len(body):
        if body[index] == "\\" and index + 1 < len(body):
            letters.add(body[index + 1])
            index += 2
            continue
        index += 1
    return letters


def text_catalog_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    """Display text lives only in the declared catalog file (CNF-010)."""
    settings = rules["textCatalog"]
    catalog = set(settings["files"])
    roots, letters = tuple(settings["roots"]), set(settings["escapeLetters"])
    findings = []
    for path in paths:
        name = path.as_posix()
        if path.suffix not in settings["extensions"] or not name.startswith(roots) or name in catalog:
            continue
        text = (root / path).read_text(encoding="utf-8").replace("\\\n", "")
        for number, prefix, body in string_literals(text):
            wide = prefix in settings["escapePrefixes"] and escaped_letters(body) & letters
            if not body.isascii() or wide:
                findings.append(Finding("CNF-010", name, f"line {number}: display text belongs in " + ", ".join(sorted(catalog))))
    return findings


def without_comments(text: str) -> str:
    """The text with comments and character literals blanked out; string literals are kept.

    c_code() blanks strings too, so the column check needs its own pass: the comment and
    character alternatives come first, so only real strings survive.
    """
    pattern = r'//[^\n]*|/\*.*?\*/|\'(?:\\.|[^\'\\])*\'|((?:u8|u|U|L)?"(?:\\.|[^"\\])*")'
    return re.sub(pattern, lambda m: m[1] or re.sub(r"[^\n]", " ", m.group()), text, flags=re.S)


def initializer_elements(text: str, at: int) -> tuple[list[str], int]:
    """The depth 0 elements of the braced initializer that starts at text[at] == '{'.

    clang-format splits a long entry into adjacent string literals, so the elements are what
    the commas of depth 0 separate, never the literals themselves.
    """
    elements, start, depth, index, inside = [], at + 1, 1, at + 1, False
    while index < len(text):
        character = text[index]
        if inside:
            inside = character != '"'
            index += 2 if character == "\\" else 1
            continue
        if character == '"':
            inside = True
        elif character in "{[(":
            depth += 1
        elif character in "}])":
            depth -= 1
            if depth == 0:
                elements.append(text[start:index])
                return elements, index + 1
        elif character == "," and depth == 1:
            elements.append(text[start:index])
            start = index + 1
        index += 1
    return elements, len(text)


def catalog_entries(text: str, prefix: str):
    """(value, columns) for every `[VALUE] = { ... }` entry; columns are the joined literals."""
    code = without_comments(text.replace("\\\n", ""))
    literal = re.compile(r'(?:u8|u|U|L)?"((?:\\.|[^"\\])*)"')
    for match in re.finditer(r"\[\s*(" + re.escape(prefix) + r"\w+)\s*\]\s*=\s*", code):
        at = match.end()
        if at >= len(code) or code[at] != "{":
            yield match[1], None
            continue
        elements, _ = initializer_elements(code, at)
        yield match[1], ["".join(literal.findall(element)) for element in elements]


def text_column_checks(root: Path, rules: dict) -> list[Finding]:
    """Every id of the display catalog carries one non-empty line per language (CNF-011)."""
    settings = rules["textCatalog"]
    languages = settings["languages"]
    header, allowed = Path(languages["enum"]), set(settings["emptyAllowed"])
    findings = []
    if not (root / header).is_file():
        return [Finding("CNF-011", header.as_posix(), "declared language enumeration is missing")]
    values = enumeration_values(c_code((root / header).read_text(encoding="utf-8")), languages["prefix"])
    if not values:
        return [Finding("CNF-011", header.as_posix(), f"no {languages['prefix']} values in the enumeration body")]
    for name in settings["files"]:
        path = root / name
        if not path.is_file():
            findings.append(Finding("CNF-011", name, "declared catalog file is missing"))
            continue
        entries = list(catalog_entries(path.read_text(encoding="utf-8"), settings["entryPrefix"]))
        if not entries:
            findings.append(Finding("CNF-011", name, f"no {settings['entryPrefix']} entries in the catalog"))
        for value, columns in entries:
            if columns is None or len(columns) != len(values):
                found = "no braced initializer" if columns is None else f"{len(columns)} columns"
                findings.append(Finding("CNF-011", name, f"{value} has {found}, expected {len(values)}"))
                continue
            for column, line in enumerate(columns):
                if not line and value not in allowed:
                    findings.append(Finding("CNF-011", name, f"{value} column {column} is empty"))
    return findings


def bundled_asset_checks(root: Path, rules: dict) -> list[Finding]:
    """Bundled assets match their manifest byte for byte, and nothing unlisted sits beside them (CNF-012)."""
    settings = rules["bundledAssets"]
    manifest = Path(settings["manifest"])
    folder = manifest.parent
    if not (root / manifest).is_file():
        return [Finding("CNF-012", manifest.as_posix(), "declared manifest is missing")]
    try:
        declared = json.loads((root / manifest).read_text(encoding="utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        return [Finding("CNF-012", manifest.as_posix(), f"manifest is not readable JSON: {error}")]
    entries, licenses = declared.get("entries", []), declared.get("licenses", [])
    if not entries:
        return [Finding("CNF-012", manifest.as_posix(), "manifest lists no entries")]
    findings, listed = [], set()
    for item in entries + licenses:
        name = str(item.get("filename", ""))
        listed.add(name)
        label = (folder / name).as_posix()
        if not name or Path(name).name != name:
            findings.append(Finding("CNF-012", manifest.as_posix(), f"filename {name!r} is not a plain file name"))
            continue
        path = root / folder / name
        if not path.is_file():
            findings.append(Finding("CNF-012", label, "listed in the manifest but missing"))
            continue
        data = path.read_bytes()
        if len(data) != item.get("bytes"):
            findings.append(Finding("CNF-012", label, f"{len(data)} bytes, manifest says {item.get('bytes')}"))
        if hashlib.sha256(data).hexdigest() != str(item.get("SHA256", "")).lower():
            findings.append(Finding("CNF-012", label, "SHA-256 differs from the manifest"))
    license_names = {str(item.get("filename", "")) for item in licenses}
    for item in entries:
        if item.get("license") not in license_names:
            findings.append(Finding("CNF-012", manifest.as_posix(), f"{item.get('filename')} names license {item.get('license')!r} not listed in licenses"))
    ignored = set(settings["ignore"])
    for path in sorted((root / folder).iterdir()):
        if path.name not in listed and path.name not in ignored:
            findings.append(Finding("CNF-012", (folder / path.name).as_posix(), "not listed in the manifest"))
    return findings


def line_table_checks(root: Path, rules: dict) -> list[Finding]:
    """Every value of a declared enumeration appears exactly once in its per-value table (CNF-009)."""
    findings = []
    for table in rules["lineTables"]:
        header, source, prefix = Path(table["enum"]), Path(table["table"]), table["prefix"]
        if not (root / header).is_file() or not (root / source).is_file():
            findings.append(Finding("CNF-009", header.as_posix(), "declared enumeration or table file is missing"))
            continue
        values = enumeration_values(c_code((root / header).read_text(encoding="utf-8")), prefix)
        if not values:
            findings.append(Finding("CNF-009", header.as_posix(), f"no {prefix} values in the enumeration body"))
            continue
        code = c_code((root / source).read_text(encoding="utf-8"))
        for value in values:
            entries = len(re.findall(r"\[\s*" + re.escape(value) + r"\s*\]\s*=", code))
            if entries != 1:
                findings.append(Finding("CNF-009", source.as_posix(), f"{value} has {entries} table entries, expected 1"))
    return findings


def waiver_checks(root: Path, paths: list[Path], today: datetime.date) -> tuple[list[Finding], dict]:
    findings, valid = [], {}
    index = root / "docs/waivers/README.md"
    index_text = index.read_text(encoding="utf-8") if index.exists() else ""
    seen = set()
    for path in paths:
        name = path.as_posix()
        if not name.startswith("docs/waivers/") or path.name in {"README.md", "0000-template.md"}:
            continue
        match = re.fullmatch(r"(WVR-\d{4})-[a-z0-9]+(?:-[a-z0-9]+)*\.md", path.name)
        if not match:
            findings.append(Finding("CNF-004", name, "invalid waiver filename"))
            continue
        identifier = match[1]
        initial_errors = len(findings)
        text = (root / path).read_text(encoding="utf-8")
        fields = dict(re.findall(r"^- (\w+):\s*(.+)$", text, re.M))
        required = {"Status", "Rule", "Issue", "Owner", "Created", "Expires", "Scope"}
        if not required.issubset(fields) or identifier in seen:
            findings.append(Finding("CNF-004", name, "missing fields or duplicate waiver ID"))
            continue
        seen.add(identifier)
        if fields["Status"] not in {"proposed", "active", "expired", "removed"}:
            findings.append(Finding("CNF-004", name, "unknown status"))
        if not re.fullmatch(r"#[1-9]\d*", fields["Issue"]) or not re.fullmatch(r"`?" + RULE_ID + r"`?", fields["Rule"]):
            findings.append(Finding("CNF-004", name, "invalid Issue or Rule"))
        scope = fields["Scope"].strip("`")
        scope_path = scope.split("#")[0]
        if "#" not in scope or any(c in scope for c in "*?\\") or ".." in Path(scope_path).parts or Path(scope_path).is_absolute() or not (root / scope_path).is_file():
            findings.append(Finding("CNF-004", name, "scope must name an existing repository file and declaration"))
        try:
            created = datetime.date.fromisoformat(fields["Created"])
            expires = datetime.date.fromisoformat(fields["Expires"])
            if expires < created or created > today:
                raise ValueError("expiry precedes creation")
        except ValueError:
            findings.append(Finding("CNF-004", name, "invalid date interval"))
            continue
        if fields["Status"] == "active":
            if expires < today:
                findings.append(Finding("CNF-004", name, "expired active waiver"))
            elif identifier not in index_text or path.name not in index_text:
                findings.append(Finding("CNF-004", name, "active waiver missing from index"))
            elif len(findings) == initial_errors:
                valid[identifier] = {"scope": scope, "rule": fields["Rule"].strip("`")}
    for identifier in set(re.findall(r"\bWVR-\d{4}\b", index_text)):
        if identifier not in valid:
            findings.append(Finding("CNF-004", "docs/waivers/README.md", f"index contains non-active waiver {identifier}"))
    return findings, valid


def document_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    findings, definitions, statuses = [], {}, {}
    for filename in rules["normativeFiles"]:
        path = root / filename
        if not path.is_file():
            findings.append(Finding("CNF-006", filename, "missing normative document"))
            continue
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r"^### (" + RULE_ID + r")\b(.*?)(?=^### |\Z)", text, re.M | re.S):
            identifier = match[1]
            if identifier in definitions:
                findings.append(Finding("CNF-006", filename, f"duplicate definition {identifier}"))
            definitions[identifier] = filename
            status = re.search(r"機械強制:\s*\*\*(active|planned|不能|不採用)\*\*", match[2])
            if not status:
                findings.append(Finding("CNF-006", filename, f"missing enforcement state {identifier}"))
            else:
                statuses[identifier] = status[1]
    gate_path = root / "docs/QUALITY_GATES.md"
    gate = gate_path.read_text(encoding="utf-8") if gate_path.exists() else ""
    matrix_part = gate.split("## 3. 強制マトリクス", 1)[-1].split("## 4.", 1)[0]
    rows = re.findall(r"^\| (" + RULE_ID + r") \| (active|planned|不能|不採用) \|", matrix_part, re.M)
    matrix = dict(rows)
    if len(matrix) != len(rows):
        findings.append(Finding("CNF-006", "docs/QUALITY_GATES.md", "duplicate matrix row"))
    for identifier in definitions.keys() | matrix.keys():
        if identifier not in definitions or identifier not in matrix or statuses.get(identifier) != matrix.get(identifier):
            findings.append(Finding("CNF-006", "docs/QUALITY_GATES.md", f"definition/matrix mismatch {identifier}"))
    proof_file = root / "docs/quality/gate-proofs.md"
    proofs = proof_file.read_text(encoding="utf-8") if proof_file.exists() else ""
    for identifier, status in matrix.items():
        if status == "active" and not re.search(r"^\| " + identifier + r" \|", proofs, re.M):
            findings.append(Finding("CNF-006", "docs/quality/gate-proofs.md", f"missing active proof row {identifier}"))
    for path in paths:
        if path.suffix != ".md":
            continue
        text = (root / path).read_text(encoding="utf-8")
        name = path.as_posix()
        if re.search(r"\{\{.*?\}\}", text):
            findings.append(Finding("CNF-006", name, "unresolved template placeholder"))
        for identifier in set(re.findall(r"\b" + RULE_ID + r"\b", text)):
            if identifier not in definitions:
                findings.append(Finding("CNF-006", name, f"undefined rule {identifier}"))
        for link in re.findall(r"\]\(([^)]+)\)", text):
            if re.match(r"[a-z]+:|#", link, re.I):
                continue
            target = link.split("#")[0]
            if target and not (root / path.parent / target).exists():
                findings.append(Finding("CNF-006", name, f"broken relative link {target}"))
    return findings


def configuration_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    findings = []
    binding_file = root / "eng/config-bindings.json"
    bindings = json.loads(binding_file.read_text(encoding="utf-8"))
    for filename, consumers in bindings.items():
        if not (root / filename).is_file():
            findings.append(Finding("CNF-007", filename, "declared configuration is missing"))
        for consumer in consumers:
            consumer_path = root / consumer
            if not consumer_path.is_file() or Path(filename).name not in consumer_path.read_text(encoding="utf-8"):
                findings.append(Finding("CNF-007", filename, f"binding missing in {consumer}"))
    for path in paths:
        name = path.as_posix()
        if any(word in path.name.lower() for word in rules["forbiddenFileWords"]):
            findings.append(Finding("CNF-005", name, "forbidden configuration filename"))
        if path.name in {".clang-tidy", ".clang-format"} and name not in bindings:
            findings.append(Finding("CNF-007", name, "unregistered tool configuration"))
        if path.suffix in rules["configurationExtensions"] or path.name in {"CMakeLists.txt", ".clang-tidy"}:
            text = (root / path).read_text(encoding="utf-8")
            for pattern in rules["disabledGatePatterns"]:
                if re.search(pattern, text):
                    findings.append(Finding("CNF-005", name, "gate disabling option"))
        if path.suffix in {".c", ".h", ".ps1", ".py", ".cmake"} and not name.startswith("tests/conformance/"):
            for number, line in enumerate((root / path).read_text(encoding="utf-8").splitlines(), 1):
                if re.search(rules["taskMarkerPattern"], line) and not re.search(r"#[1-9]\d*", line):
                    findings.append(Finding("CNF-008", name, f"line {number}: task marker needs an Issue number"))
    return findings


def architecture_checks(root: Path, paths: list[Path], build_dir: Path | None) -> list[Finding]:
    findings = []
    graph = json.loads((root / "eng/architecture.json").read_text(encoding="utf-8"))
    modules = graph["modules"]
    if graph["runtimeDependencies"]:
        findings.append(Finding("QLT-011", "eng/architecture.json", "runtime dependencies require an ADR, pinned lock, and gate implementation"))
    for module, settings in modules.items():
        if module in settings["dependencies"] or any(d not in modules for d in settings["dependencies"]):
            findings.append(Finding("ARC-002", "eng/architecture.json", f"invalid dependency list for {module}"))
    def visit(node: str, stack: tuple[str, ...]) -> None:
        if node in stack:
            findings.append(Finding("ARC-002", "eng/architecture.json", "cyclic module graph"))
            return
        for child in modules[node]["dependencies"]:
            if child in modules:
                visit(child, stack + (node,))
    for module in modules:
        visit(module, ())
    def owner(source: str) -> str | None:
        return next((m for m, s in modules.items() if source.startswith(s["path"] + "/")), None)
    source_paths = {p.as_posix() for p in paths if p.suffix in {".c", ".h"}}
    for path in source_paths:
        if path.startswith("src/") and owner(path) is None:
            findings.append(Finding("ARC-002", path, "source has no approved module"))
        if not path.startswith("src/"):
            continue
        source_owner = owner(path)
        for include in re.findall(r'^\s*#\s*include\s*"([^"]+)"', (root / path).read_text(encoding="utf-8"), re.M):
            resolved = (root / Path(path).parent / include).resolve()
            candidates = [resolved] + [(root / s["path"] / include).resolve() for s in modules.values()]
            for candidate in candidates:
                if not candidate.is_relative_to(root.resolve()):
                    continue
                destination = owner(candidate.relative_to(root.resolve()).as_posix())
                if candidate.is_file() and source_owner and destination and destination != source_owner and destination not in modules[source_owner]["dependencies"]:
                    findings.append(Finding("ARC-002", path, f"forbidden include {include}"))
    if build_dir is None:
        return findings
    reply = build_dir / ".cmake/api/v1/reply"
    indexes = sorted(reply.glob("index-*.json"))
    if not indexes:
        return [Finding("ARC-002", str(reply), "CMake File API reply is missing")]
    index = json.loads(indexes[-1].read_text(encoding="utf-8"))
    model = json.loads((reply / index["reply"]["codemodel-v2"]["jsonFile"]).read_text(encoding="utf-8"))
    compiled = set()
    for config in model["configurations"]:
        targets = {}
        for entry in config["targets"]:
            target = json.loads((reply / entry["jsonFile"]).read_text(encoding="utf-8"))
            sources = [s["path"].replace("\\", "/") for s in target.get("sources", []) if not s.get("isGenerated")]
            owners = {owner(s) for s in sources}
            if len(owners) != 1 or None in owners:
                findings.append(Finding("ARC-002", entry["name"], "target has unowned or mixed-module sources"))
            targets[entry["id"]] = (target, next(iter(owners)) if len(owners) == 1 else None)
            compiled.update(s for s in sources if Path(s).suffix == ".c")
        for target, module in targets.values():
            if module is None:
                continue
            for dependency in target.get("dependencies", []):
                destination = targets.get(dependency["id"], ({}, None))[1]
                if destination not in modules[module]["dependencies"]:
                    findings.append(Finding("ARC-002", target["name"], f"forbidden target dependency {destination}"))
    for source in source_paths:
        if source.startswith(("src/", "tests/build/", "tests/unit/", "tests/win32/")) and Path(source).suffix == ".c" and source not in compiled:
            findings.append(Finding("ARC-002", source, "translation unit is absent from the build"))
    return findings


def check(root: Path, today: datetime.date, build_dir: Path | None = None) -> list[Finding]:
    paths = inventory(root)
    rules = json.loads((root / "eng/conformance-rules.json").read_text(encoding="utf-8"))
    findings, waivers = waiver_checks(root, paths, today)
    findings.extend(document_checks(root, paths, rules))
    findings.extend(configuration_checks(root, paths, rules))
    findings.extend(tidy_alias_checks(root, rules))
    findings.extend(architecture_checks(root, paths, build_dir))
    findings.extend(line_table_checks(root, rules))
    findings.extend(text_catalog_checks(root, paths, rules))
    findings.extend(text_column_checks(root, rules))
    findings.extend(bundled_asset_checks(root, rules))
    for path in paths:
        if path.suffix in rules["cExtensions"]:
            findings.extend(source_checks(path.as_posix(), (root / path).read_text(encoding="utf-8"), rules, waivers))
    return findings


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--today", type=datetime.date.fromisoformat)
    args = parser.parse_args()
    today = args.today or datetime.datetime.now(datetime.timezone.utc).date()
    findings = check(args.root.resolve(), today, args.build_dir)
    for finding in findings:
        print(finding)
    print(f"Conformance: {len(findings)} violation(s)")
    return int(bool(findings))


if __name__ == "__main__":
    raise SystemExit(main())
