import datetime
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "eng"))
import conformance as cnf

spec = importlib.util.spec_from_file_location("git_conventions", ROOT / "eng/git-conventions.py")
git_conventions = importlib.util.module_from_spec(spec)
spec.loader.exec_module(git_conventions)
RULES = json.loads((ROOT / "eng/conformance-rules.json").read_text(encoding="utf-8"))
TODAY = datetime.date(2026, 9, 9)


class SourceChecks(unittest.TestCase):
    def ids(self, source, path="src/core/note_id.h", waivers=None):
        return {f.rule for f in cnf.source_checks(path, source, RULES, waivers or {})}

    def test_cnf001_positive(self):
        self.assertFalse(self.ids('struct note_id; // struct note_helper {};\n'))

    def test_cnf001_negative_snake(self):
        self.assertIn("CNF-001", self.ids("struct note_helper { int v; };", "src/core/note_helper.h"))

    def test_cnf001_negative_camel(self):
        self.assertIn("CNF-001", self.ids("typedef struct { int v; } NoteManager;", "src/core/NoteManager.h"))

    def test_cnf001_module(self):
        self.assertIn("CNF-001", self.ids("", "src/core/utils/note_id.h"))

    def test_cnf002_positive(self):
        self.assertNotIn("CNF-002", self.ids("struct note_id { int value; };"))

    def test_cnf002_opaque_positive(self):
        self.assertNotIn("CNF-002", self.ids("struct note_id;\nstruct note_id *note_id_parse(const char *text);"))

    def test_cnf002_negative_two_types(self):
        self.assertIn("CNF-002", self.ids("struct note_id { int v; };\nenum note_kind { NOTE_A };"))

    def test_cnf002_filename(self):
        self.assertIn("CNF-002", self.ids("struct category { int v; };"))

    def test_cnf002_nested_positive(self):
        self.assertNotIn("CNF-002", self.ids("struct note_id { struct { int v; } inner; };"))

    def test_cnf002_function_prefix_positive(self):
        source = "#include \"note_id.h\"\nstatic int count(void) { return 1; }\nint note_id_value(void)\n{\n    return count();\n}\n"
        self.assertNotIn("CNF-002", self.ids(source, "src/core/note_id.c"))

    def test_cnf002_function_prefix_negative(self):
        source = "int read_value(void)\n{\n    return 1;\n}\n"
        self.assertIn("CNF-002", self.ids(source, "src/core/note_id.c"))

    def test_cnf002_app_main_allowed(self):
        self.assertNotIn("CNF-002", self.ids("int wWinMain(void)\n{\n    return 0;\n}\n", "src/app/main.c"))

    def test_cnf003_quoted_pragma_positive(self):
        self.assertNotIn("CNF-003", self.ids('const char *text = "#pragma clang diagnostic ignored";'))

    def test_cnf003_positive(self):
        waivers = {"WVR-0001": {"scope": "src/core/note_id.h#note_id", "rule": "C-003"}}
        self.assertNotIn("CNF-003", self.ids("// Waiver: WVR-0001\n// NOLINTNEXTLINE(readability-function-size)\nstruct note_id;", waivers=waivers))

    def test_cnf003_negative(self):
        self.assertIn("CNF-003", self.ids("// NOLINTNEXTLINE(check)\nstruct note_id;"))

    def test_cnf003_broad(self):
        for source in ["#pragma clang diagnostic ignored \"-Wswitch-enum\"", "#pragma warning(disable: 4062)", "_Pragma(\"clang diagnostic push\")", "// NOLINT", "// NOLINTBEGIN(check)"]:
            with self.subTest(source=source):
                self.assertIn("CNF-003", self.ids(source))

    def test_cnf003_wrong_scope(self):
        waivers = {"WVR-0001": {"scope": "src/core/other.h#other", "rule": "C-003"}}
        self.assertIn("CNF-003", self.ids("// Waiver: WVR-0001\n// NOLINTNEXTLINE(check)", waivers=waivers))

    ABI_SOURCE = ("// ABI: WINHTTP_STATUS_CALLBACK\n// NOLINTNEXTLINE(readability-function-size)\n"
                  "static void callback(int a, int b, int c, int d, int e) {}\n"
                  "WINHTTP_STATUS_CALLBACK typed = callback;\n")

    def test_cnf003_abi_positive(self):
        self.assertNotIn("CNF-003", self.ids(self.ABI_SOURCE, "src/adapters/win32/image_download.c"))

    def test_cnf003_abi_unlisted_type(self):
        source = self.ABI_SOURCE.replace("WINHTTP_STATUS_CALLBACK", "folio_callback")
        self.assertIn("CNF-003", self.ids(source, "src/adapters/win32/image_download.c"))

    def test_cnf003_abi_type_unused_in_code(self):
        source = self.ABI_SOURCE.replace("WINHTTP_STATUS_CALLBACK typed = callback;\n", "/* WINHTTP_STATUS_CALLBACK */\n")
        self.assertIn("CNF-003", self.ids(source, "src/adapters/win32/image_download.c"))

    def test_cnf003_abi_other_checks(self):
        for check in ["readability-function-size,readability-function-cognitive-complexity", "readability-function-cognitive-complexity", "readability-function-size.extra"]:
            with self.subTest(check=check):
                source = self.ABI_SOURCE.replace("NOLINTNEXTLINE(readability-function-size)", f"NOLINTNEXTLINE({check})")
                self.assertIn("CNF-003", self.ids(source, "src/adapters/win32/image_download.c"))

    def test_arc007_negative(self):
        for path in ["src/core/note_id.c", "tests/build/probe.c", "src/ui/win32/drawer.c"]:
            with self.subTest(path=path):
                self.assertIn("ARC-007", self.ids("long now = (long)time(0);", path))

    def test_arc007_adapter_positive(self):
        self.assertNotIn("ARC-007", self.ids("long now = (long)time(0);", "src/adapters/win32/clock.c"))

    def test_arc007_literals_positive(self):
        self.assertNotIn("ARC-007", self.ids('const char *s = "time(0)"; // getenv()'))

    def test_arc003_negative(self):
        for header in ["<windows.h>", "<stdio.h>", "<time.h>"]:
            with self.subTest(header=header):
                self.assertIn("ARC-003", self.ids(f"#include {header}", "src/core/note_id.c"))

    def test_arc003_adapter_positive(self):
        self.assertNotIn("ARC-003", self.ids("#include <windows.h>", "src/adapters/win32/file_store.c"))

    def details(self, source, path="src/ui/win32/note_pane.c"):
        return [f.detail for f in cnf.source_checks(path, source, RULES, {}) if f.rule == "CNF-013"]

    def test_cnf013_forbidden_names(self):
        for name in RULES["abortingCalls"]["forbidden"]:
            with self.subTest(name=name):
                found = self.details(f"static void fill(char *out)\n{{\n    (void){name}(out, 4, \"x\");\n}}\n")
                self.assertEqual(1, len(found))
                self.assertIn("line 3", found[0])

    def test_cnf013_forbidden_name_without_a_call(self):
        """An alias or a function pointer reaches the same function, so the bare name is refused too."""
        self.assertTrue(self.details("#define copy_text strcpy_s\n"))

    def test_cnf013_truncating_call_needs_the_marker(self):
        for name in RULES["abortingCalls"]["truncating"]:
            with self.subTest(name=name):
                self.assertTrue(self.details(f"static void fill(wchar_t *out, const wchar_t *in)\n{{\n    (void){name}(out, 4, in, 3);\n}}\n"))
                self.assertEqual([], self.details(f"static void fill(wchar_t *out, const wchar_t *in)\n{{\n    (void){name}(out, 4, in, _TRUNCATE);\n}}\n"))

    def test_cnf013_marker_must_sit_inside_the_call(self):
        source = "static void fill(wchar_t *out, const wchar_t *in)\n{\n    (void)wcsncpy_s(out, measure(4), in, 3);\n    use(_TRUNCATE);\n}\n"
        self.assertTrue(self.details(source))

    def test_cnf013_marker_in_a_nested_argument_and_across_lines(self):
        source = "static void fill(wchar_t *out)\n{\n    (void)_snwprintf_s(out, count(out),\n                       _TRUNCATE, L\"%zu\", size(1));\n}\n"
        self.assertEqual([], self.details(source))

    def test_cnf013_truncating_name_without_a_call(self):
        self.assertTrue(self.details("static void *const copy = wcsncpy_s;\n"))

    def test_cnf013_comments_and_strings_are_out_of_scope(self):
        self.assertEqual([], self.details('/* strcpy_s は使わない */\nstatic const char note[] = "swprintf_s";\n// wcscpy_s\n'))

    def test_cnf013_longer_names_are_not_the_forbidden_ones(self):
        self.assertEqual([], self.details("static int my_strcpy_s_count(void)\n{\n    return bounded_text_copy_s1();\n}\n"))

    def test_cnf013_tests_are_out_of_scope(self):
        self.assertEqual([], self.details("static void fill(char *out)\n{\n    (void)strcpy_s(out, 4, \"x\");\n}\n", "tests/unit/text_tests.c"))

    def test_cnf013_repository_has_no_aborting_call(self):
        found = []
        for path in cnf.inventory(ROOT):
            if path.suffix in RULES["cExtensions"]:
                found += self.details((ROOT / path).read_text(encoding="utf-8"), path.as_posix())
        self.assertEqual([], found)


class RepositoryChecks(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)

    def write(self, path, text):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")

    def paths(self):
        return [p.relative_to(self.root) for p in self.root.rglob("*") if p.is_file()]

    TIDY = ("Checks: '-*,readability-function-size,google-readability-function-size'\n"
            "CheckOptions:\n"
            "  readability-function-size.LineThreshold: 60\n"
            "  readability-function-size.NestingThreshold: 3\n"
            "  readability-function-size.ParameterThreshold: 4\n"
            "  google-readability-function-size.LineThreshold: 60\n"
            "  google-readability-function-size.NestingThreshold: 3\n"
            "  google-readability-function-size.ParameterThreshold: none\n")

    def test_tidy_alias_positive(self):
        self.write(".clang-tidy", self.TIDY)
        self.assertEqual([], cnf.tidy_alias_checks(self.root, RULES))

    def test_tidy_alias_repository(self):
        self.assertEqual([], cnf.tidy_alias_checks(ROOT, RULES))

    def test_tidy_alias_negative(self):
        cases = {
            "missing alias": self.TIDY.replace(",google-readability-function-size'", "'"),
            "other line limit": self.TIDY.replace("google-readability-function-size.LineThreshold: 60", "google-readability-function-size.LineThreshold: 200"),
            "no nesting limit": self.TIDY.replace("  google-readability-function-size.NestingThreshold: 3\n", ""),
            "parameter limit": self.TIDY.replace("ParameterThreshold: none", "ParameterThreshold: 9"),
            "no file": None,
        }
        for name, text in cases.items():
            with self.subTest(case=name):
                (self.root / ".clang-tidy").unlink(missing_ok=True)
                if text is not None:
                    self.write(".clang-tidy", text)
                self.assertTrue(cnf.tidy_alias_checks(self.root, RULES))
                self.assertEqual({"CNF-003"}, {f.rule for f in cnf.tidy_alias_checks(self.root, RULES)})

    def seed_waiver(self, expires="2026-09-10"):
        self.write("src/core/note_id.h", "struct note_id;")
        self.write("docs/waivers/README.md", "[WVR-0001](WVR-0001-note-id.md)")
        self.write("docs/waivers/WVR-0001-note-id.md", f"- Status: active\n- Rule: C-003\n- Issue: #1\n- Owner: hide\n- Created: 2026-09-01\n- Expires: {expires}\n- Scope: src/core/note_id.h#note_id\n")

    def test_cnf004_positive(self):
        self.seed_waiver()
        errors, valid = cnf.waiver_checks(self.root, self.paths(), TODAY)
        self.assertEqual([], errors)
        self.assertIn("WVR-0001", valid)

    def test_cnf004_expired(self):
        self.seed_waiver("2026-09-08")
        errors, valid = cnf.waiver_checks(self.root, self.paths(), TODAY)
        self.assertIn("CNF-004", {f.rule for f in errors})
        self.assertNotIn("WVR-0001", valid)

    def test_cnf004_expiry_day_valid(self):
        self.seed_waiver("2026-09-09")
        self.assertFalse(cnf.waiver_checks(self.root, self.paths(), TODAY)[0])

    def test_cnf004_missing_field(self):
        self.seed_waiver()
        self.write("docs/waivers/WVR-0001-note-id.md", "- Status: active")
        self.assertTrue(cnf.waiver_checks(self.root, self.paths(), TODAY)[0])

    def test_cnf004_stale_index(self):
        self.write("docs/waivers/README.md", "WVR-0001")
        self.assertTrue(cnf.waiver_checks(self.root, self.paths(), TODAY)[0])

    def test_cnf004_bad_scope_is_not_valid(self):
        self.seed_waiver()
        path = self.root / "docs/waivers/WVR-0001-note-id.md"
        path.write_text(path.read_text(encoding="utf-8").replace("src/core/note_id.h#note_id", "../outside.h#note_id"), encoding="utf-8")
        errors, valid = cnf.waiver_checks(self.root, self.paths(), TODAY)
        self.assertTrue(errors)
        self.assertNotIn("WVR-0001", valid)

    def seed_config(self):
        self.write("eng/config-bindings.json", '{".clang-tidy": ["CMakeLists.txt"]}')
        self.write(".clang-tidy", "WarningsAsErrors: '*'\n")
        self.write("CMakeLists.txt", '# read .clang-tidy\n')

    def config_ids(self):
        return {f.rule for f in cnf.configuration_checks(self.root, self.paths(), RULES)}

    def test_cnf005_positive(self):
        self.seed_config()
        self.assertFalse(self.config_ids())

    def test_cnf005_filename(self):
        self.seed_config()
        self.write("baseline.json", "{}")
        self.assertIn("CNF-005", self.config_ids())

    def test_cnf005_option(self):
        self.seed_config()
        for option in ["add_compile_options(/WX-)", "add_compile_options(-Wno-error)", "add_compile_options(-w)"]:
            with self.subTest(option=option):
                self.write("eng/options.cmake", option)
                self.assertIn("CNF-005", self.config_ids())

    def test_cnf005_named_warning_switch_is_not_disabling(self):
        self.seed_config()
        self.write("eng/options.cmake", "add_compile_options(-Wno-switch-default -Wswitch-enum)")
        self.assertNotIn("CNF-005", self.config_ids())

    def test_cnf007_positive(self):
        self.seed_config()
        self.assertNotIn("CNF-007", self.config_ids())

    def test_cnf007_missing_binding(self):
        self.seed_config()
        self.write("CMakeLists.txt", "project(test)")
        self.assertIn("CNF-007", self.config_ids())

    def test_cnf007_extra_config(self):
        self.seed_config()
        self.write("src/.clang-tidy", "Checks: '*'")
        self.assertIn("CNF-007", self.config_ids())

    def test_cnf008_positive(self):
        self.seed_config()
        self.write("src/note_id.c", "// TODO #1: implement")
        self.assertNotIn("CNF-008", self.config_ids())

    def test_cnf008_negative(self):
        self.seed_config()
        self.write("src/note_id.c", "// FIXME: implement")
        self.assertIn("CNF-008", self.config_ids())

    def seed_docs(self):
        self.write("docs/QUALITY_GATES.md", "### CNF-006 — documents\n- 機械強制: **active**\n\n## 3. 強制マトリクス\n| CNF-006 | active | checker |\n\n## 4. Gates\n")
        self.write("docs/quality/gate-proofs.md", "| CNF-006 | test | passed |")

    def doc_errors(self):
        return cnf.document_checks(self.root, self.paths(), {"normativeFiles": ["docs/QUALITY_GATES.md"]})

    def test_cnf006_positive(self):
        self.seed_docs()
        self.assertFalse(self.doc_errors())

    def test_cnf006_undefined(self):
        self.seed_docs()
        self.write("README.md", "C-999")
        self.assertTrue(any("undefined" in f.detail for f in self.doc_errors()))

    def test_cnf006_placeholder(self):
        self.seed_docs()
        self.write("README.md", "{{TOOL}}")
        self.assertTrue(any("placeholder" in f.detail for f in self.doc_errors()))

    def test_cnf006_missing_proof(self):
        self.seed_docs()
        self.write("docs/quality/gate-proofs.md", "")
        self.assertTrue(any("proof" in f.detail for f in self.doc_errors()))

    def test_cnf006_duplicate(self):
        self.seed_docs()
        path = self.root / "docs/QUALITY_GATES.md"
        path.write_text(path.read_text(encoding="utf-8") + "\n### CNF-006 — duplicate\n- 機械強制: **active**\n", encoding="utf-8")
        self.assertTrue(any("duplicate" in f.detail for f in self.doc_errors()))

    def test_cnf006_status_mismatch(self):
        self.seed_docs()
        path = self.root / "docs/QUALITY_GATES.md"
        path.write_text(path.read_text(encoding="utf-8").replace("**active**", "**planned**"), encoding="utf-8")
        self.assertTrue(any("mismatch" in f.detail for f in self.doc_errors()))

    def seed_line_table(self, table):
        self.write("src/application/folio_state_outcome.h", "enum folio_state_outcome : unsigned char\n{\n    FOLIO_STATE_READY,\n    /* FOLIO_STATE_COMMENTED は注記なので数えない */\n    FOLIO_STATE_FILTERED\n};\n")
        self.write("src/application/folio_state.c", table)

    def line_table_findings(self):
        rules = {"lineTables": [{"enum": "src/application/folio_state_outcome.h", "table": "src/application/folio_state.c", "prefix": "FOLIO_STATE_"}]}
        return cnf.line_table_checks(self.root, rules)

    def test_cnf009_positive(self):
        self.seed_line_table('static const char *const lines[] = {\n    [FOLIO_STATE_READY] = "",\n    [FOLIO_STATE_FILTERED] = "絞り込み中",\n};\n')
        self.assertEqual([], self.line_table_findings())

    def test_cnf009_missing_value(self):
        self.seed_line_table('static const char *const lines[] = {\n    [FOLIO_STATE_READY] = "",\n};\n')
        findings = self.line_table_findings()
        self.assertTrue(any(f.rule == "CNF-009" and "FOLIO_STATE_FILTERED has 0" in f.detail for f in findings))

    def test_cnf009_duplicate_value(self):
        self.seed_line_table('static const char *const lines[] = {\n    [FOLIO_STATE_READY] = "",\n    [FOLIO_STATE_FILTERED] = "a",\n    [FOLIO_STATE_FILTERED] = "b",\n};\n')
        findings = self.line_table_findings()
        self.assertTrue(any(f.rule == "CNF-009" and "FOLIO_STATE_FILTERED has 2" in f.detail for f in findings))

    def test_cnf009_commented_entry_does_not_count(self):
        self.seed_line_table('static const char *const lines[] = {\n    [FOLIO_STATE_READY] = "",\n    /* [FOLIO_STATE_FILTERED] = "絞り込み中" */\n};\n')
        self.assertTrue(any(f.rule == "CNF-009" for f in self.line_table_findings()))

    def test_cnf009_missing_file(self):
        self.write("src/application/folio_state_outcome.h", "enum folio_state_outcome { FOLIO_STATE_READY };\n")
        self.assertTrue(any("missing" in f.detail for f in self.line_table_findings()))

    def test_cnf009_repository_table_is_complete(self):
        rules = json.loads((ROOT / "eng/conformance-rules.json").read_text(encoding="utf-8"))
        self.assertEqual([], cnf.line_table_checks(ROOT, rules))

    def catalog_findings(self, source, path="src/ui/win32/folio_window.c"):
        self.write(path, source)
        return [f for f in cnf.text_catalog_checks(self.root, self.paths(), RULES) if f.rule == "CNF-010"]

    def test_cnf010_positive_ascii(self):
        self.assertEqual([], self.catalog_findings('static const wchar_t face[] = L"Consolas";\n'))

    def test_cnf010_negative_non_ascii(self):
        findings = self.catalog_findings('static const char line[] = "保存";\n')
        self.assertTrue(any("line 1" in f.detail for f in findings))

    def test_cnf010_negative_wide_escape(self):
        self.assertTrue(self.catalog_findings('static const wchar_t mark[] = L"\\x2212";\n'))

    def test_cnf010_narrow_escape_is_not_display_text(self):
        """The UTF-8 BOM byte sequence is narrow, so clause (b) leaves it alone."""
        self.assertEqual([], self.catalog_findings('static const char bom[] = "\\xEF\\xBB\\xBF";\n'))

    def test_cnf010_escaped_backslash_is_not_an_escape(self):
        """A UNC prefix ends with an escaped backslash before the U; that is not a \\U escape."""
        self.assertEqual([], self.catalog_findings('static const wchar_t unc[] = L"\\\\\\\\?\\\\UNC\\\\";\n'))

    def test_cnf010_character_literal_is_out_of_scope(self):
        self.assertEqual([], self.catalog_findings("static const char escape = '\\x1b';\n"))

    def test_cnf010_comment_is_out_of_scope(self):
        self.assertEqual([], self.catalog_findings('/* 表示文言は ui_text.c だけが持つ */\nstruct folio_window;\n'))

    def test_cnf010_catalog_file_may_hold_the_text(self):
        self.assertEqual([], self.catalog_findings('static const char *const catalog[] = {"保存"};\n', "src/core/ui_text.c"))

    def test_cnf010_tests_are_out_of_scope(self):
        self.assertEqual([], self.catalog_findings('static const char expected[] = "保存";\n', "tests/unit/ui_text_tests.c"))

    def test_cnf010_repository_has_no_second_catalog(self):
        self.assertEqual([], cnf.text_catalog_checks(ROOT, cnf.inventory(ROOT), RULES))

    def column_rules(self):
        rules = json.loads(json.dumps(RULES))
        rules["textCatalog"]["files"] = ["src/core/ui_text.c"]
        rules["textCatalog"]["languages"] = {"enum": "src/core/folio_language.h", "prefix": "FOLIO_LANGUAGE_"}
        return rules

    def seed_columns(self, catalog, languages="enum folio_language : unsigned char\n{\n    FOLIO_LANGUAGE_JA,\n    FOLIO_LANGUAGE_EN,\n    FOLIO_LANGUAGE_ZH_HANS\n};\n"):
        self.write("src/core/folio_language.h", languages)
        self.write("src/core/ui_text.c", catalog)
        return cnf.text_column_checks(self.root, self.column_rules())

    def test_cnf011_positive(self):
        self.assertEqual([], self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n    [UI_TEXT_SAVE] = {"保存", "Save", "保存"},\n};\n'))

    def test_cnf011_adjacent_literals_are_one_column(self):
        """clang-format splits a long entry in two; the commas of depth 0 still count three."""
        self.assertEqual([], self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n    [UI_TEXT_LONG] = {"日本語の"\n         "続き",\n        "English "\n        "continued",\n        "中文"},\n};\n'))

    def test_cnf011_missing_column(self):
        findings = self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n    [UI_TEXT_SAVE] = {"保存", "Save"},\n};\n')
        self.assertTrue(any(f.rule == "CNF-011" and "UI_TEXT_SAVE has 2 columns, expected 3" in f.detail for f in findings))

    def test_cnf011_empty_column(self):
        findings = self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n    [UI_TEXT_SAVE] = {"保存", "", "保存"},\n};\n')
        self.assertTrue(any(f.rule == "CNF-011" and "UI_TEXT_SAVE column 1 is empty" in f.detail for f in findings))

    def test_cnf011_only_the_declared_id_may_be_empty(self):
        self.assertEqual([], self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n};\n'))

    def test_cnf011_plain_entry_is_not_a_row_of_columns(self):
        findings = self.seed_columns('static const char *const c[] = {\n    [UI_TEXT_EMPTY] = "",\n};\n')
        self.assertTrue(any("no braced initializer" in f.detail for f in findings))

    def test_cnf011_commented_entry_does_not_count(self):
        findings = self.seed_columns('static const char *const c[][3] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n    /* [UI_TEXT_SAVE] = {"保存"} */\n};\n')
        self.assertEqual([], findings)

    def test_cnf011_follows_the_language_enumeration(self):
        """A fourth language makes every three-column entry incomplete."""
        findings = self.seed_columns(
            'static const char *const c[][4] = {\n    [UI_TEXT_EMPTY] = {"", "", ""},\n};\n',
            "enum folio_language : unsigned char\n{\n    FOLIO_LANGUAGE_JA,\n    FOLIO_LANGUAGE_EN,\n    FOLIO_LANGUAGE_ZH_HANS,\n    FOLIO_LANGUAGE_KO\n};\n")
        self.assertTrue(any("expected 4" in f.detail for f in findings))

    def test_cnf011_empty_catalog_is_refused(self):
        findings = self.seed_columns("static const char *const c[][3] = {};\n")
        self.assertTrue(any("no UI_TEXT_ entries" in f.detail for f in findings))

    def test_cnf011_repository_catalog_is_complete(self):
        rules = json.loads((ROOT / "eng/conformance-rules.json").read_text(encoding="utf-8"))
        self.assertEqual([], cnf.text_column_checks(ROOT, rules))

    def test_arc002_graph_cycle(self):
        self.write("eng/architecture.json", json.dumps({"modules": {"core": {"path": "src/core", "dependencies": ["core"]}}, "runtimeDependencies": []}))
        self.assertIn("ARC-002", {f.rule for f in cnf.architecture_checks(self.root, self.paths(), None)})

    def test_arc002_relative_include(self):
        graph = json.loads((ROOT / "eng/architecture.json").read_text(encoding="utf-8"))
        self.write("eng/architecture.json", json.dumps(graph))
        self.write("src/core/note_id.h", '#include "../ui/win32/drawer.h"')
        self.write("src/ui/win32/drawer.h", "struct drawer;")
        self.assertIn("ARC-002", {f.rule for f in cnf.architecture_checks(self.root, self.paths(), None)})

    def seed_build_graph(self, include_unit):
        graph = json.loads((ROOT / "eng/architecture.json").read_text(encoding="utf-8"))
        self.write("eng/architecture.json", json.dumps(graph))
        self.write("tests/unit/sample.c", "int main(void) { return 0; }")
        reply = "build/.cmake/api/v1/reply/"
        self.write(reply + "index-1.json", json.dumps({"reply": {"codemodel-v2": {"jsonFile": "model.json"}}}))
        targets = [{"id": "unit", "name": "unit", "jsonFile": "unit.json"}] if include_unit else []
        self.write(reply + "model.json", json.dumps({"configurations": [{"targets": targets}]}))
        self.write(reply + "unit.json", json.dumps({"name": "unit", "sources": [{"path": "tests/unit/sample.c"}]}))

    def test_arc002_unit_translation_present(self):
        self.seed_build_graph(True)
        self.assertFalse(cnf.architecture_checks(self.root, self.paths(), self.root / "build"))

    def test_arc002_unit_translation_missing(self):
        self.seed_build_graph(False)
        findings = cnf.architecture_checks(self.root, self.paths(), self.root / "build")
        self.assertTrue(any(f.rule == "ARC-002" and "absent from the build" in f.detail for f in findings))


class GitChecks(unittest.TestCase):
    def test_valid(self):
        self.assertEqual([], git_conventions.validate("build: 検査を固定する (#1)"))

    def test_missing_issue(self):
        self.assertTrue(git_conventions.validate("build: 検査を固定する"))

    def test_english_description(self):
        self.assertTrue(git_conventions.validate("build: enforce checks (#1)"))

    def test_breaking_footer(self):
        self.assertTrue(git_conventions.validate("build!: 契約を変える (#1)"))
        self.assertFalse(git_conventions.validate("build!: 契約を変える (#1)\n\nBREAKING CHANGE: 契約を更新"))


if __name__ == "__main__":
    unittest.main()
