#!/usr/bin/env python3
"""Genera .context/deps.json (archivo -> imports, importedBy, symbols).

Usa tree-sitter (C/C++/Python) para extraer símbolos/definiciones y resolver
imports locales entre archivos del proyecto. No requiere bases de datos.
"""
from __future__ import annotations

import argparse
import json
import posixpath
import re
import sys
from pathlib import Path

from tree_sitter import Language, Parser

import tree_sitter_c
import tree_sitter_cpp
import tree_sitter_python

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ROOTS = ["native/src", "native/tests", "native/cores/retrou64", "tools", "scripts"]
EXTENSIONS = {
    ".c": "c",
    ".h": "cpp",
    ".hh": "cpp",
    ".hpp": "cpp",
    ".hxx": "cpp",
    ".cc": "cpp",
    ".cpp": "cpp",
    ".cxx": "cpp",
    ".py": "python",
}

CPP = Language(tree_sitter_cpp.language())
C_LANG = Language(tree_sitter_c.language())
PY = Language(tree_sitter_python.language())


def text_of(source: bytes, node) -> str:
    return source[node.start_byte:node.end_byte].decode("utf-8", "replace")


def declarator_name(source: bytes, node) -> str | None:
    if node is None:
        return None
    node_type = node.type
    if node_type in ("identifier", "field_identifier", "type_identifier"):
        return text_of(source, node)
    if node_type == "qualified_identifier":
        name = node.child_by_field_name("name")
        return declarator_name(source, name) if name is not None else None
    if node_type in ("destructor_name", "operator_name", "literal_operator"):
        return text_of(source, node).strip()
    if node_type == "template_function":
        name = node.child_by_field_name("name")
        if name is not None:
            return declarator_name(source, name)
    child = node.child_by_field_name("declarator")
    if child is not None:
        return declarator_name(source, child)
    for child in node.children:
        found = declarator_name(source, child)
        if found:
            return found
    return None


def extract_cpp_symbols(source: bytes, tree) -> list[str]:
    symbols: set[str] = set()
    stack = [tree.root_node]
    while stack:
        node = stack.pop()
        stack.extend(node.children)
        node_type = node.type
        if node_type == "function_definition":
            name = declarator_name(source, node.child_by_field_name("declarator"))
            if name:
                symbols.add(name)
        elif node_type in ("struct_specifier", "class_specifier", "union_specifier", "enum_specifier"):
            name_node = node.child_by_field_name("name")
            if name_node is not None:
                name = text_of(source, name_node)
                if name:
                    symbols.add(name)
        elif node_type == "type_definition":
            name = declarator_name(source, node.child_by_field_name("declarator"))
            if name:
                symbols.add(name)
        elif node_type == "alias_declaration":
            name_node = node.child_by_field_name("name")
            if name_node is not None:
                symbols.add(text_of(source, name_node))
        elif node_type in ("preproc_def", "preproc_function_def"):
            name_node = node.child_by_field_name("name")
            if name_node is None:
                for child in node.children:
                    if child.type == "identifier":
                        name_node = child
                        break
            if name_node is not None:
                symbols.add(text_of(source, name_node))
    return sorted(symbols)


def extract_cpp_includes(source: bytes, tree, file_rel: str, file_set: set[str], roots: list[str]) -> list[str]:
    raw_specs: list[str] = []
    stack = [tree.root_node]
    while stack:
        node = stack.pop()
        stack.extend(node.children)
        if node.type != "preproc_include":
            continue
        path_node = node.child_by_field_name("path")
        if path_node is None:
            for child in node.children:
                if child.type in ("string_literal", "system_lib_string"):
                    path_node = child
                    break
        if path_node is None:
            continue
        spec = text_of(source, path_node).strip()
        if len(spec) >= 2 and spec[0] == '"' and spec[-1] == '"':
            raw_specs.append(spec[1:-1])
        # <...> son cabeceras de sistema/externas; no forman parte del grafo local.

    resolved: set[str] = set()
    search_bases = [posixpath.dirname(file_rel), *roots, "native/src", "native/src/gx2", "native/src/n64", "native/tests"]
    for spec in raw_specs:
        for base in search_bases:
            candidate = posixpath.normpath(posixpath.join(base, spec))
            if candidate in file_set:
                resolved.add(candidate)
                break
    return sorted(resolved)


def extract_python_info(source: bytes, tree, file_rel: str, file_set: set[str]) -> tuple[list[str], list[str]]:
    symbols: set[str] = set()
    modules: set[str] = set()
    stack = [tree.root_node]
    while stack:
        node = stack.pop()
        stack.extend(node.children)
        node_type = node.type
        if node_type in ("class_definition", "function_definition"):
            name_node = node.child_by_field_name("name")
            if name_node is not None:
                symbols.add(text_of(source, name_node))
        elif node_type == "import_statement":
            for child in node.children:
                if child.type in ("dotted_name", "aliased_import"):
                    if child.type == "aliased_import":
                        name = child.child_by_field_name("name")
                        if name is not None:
                            modules.add(text_of(source, name))
                    else:
                        modules.add(text_of(source, child))
        elif node_type == "import_from_statement":
            module_node = node.child_by_field_name("module_name")
            if module_node is not None:
                modules.add(text_of(source, module_node))

    resolved: set[str] = set()
    for module in modules:
        if module.startswith("."):
            continue
        rel = module.replace(".", "/")
        bases = [posixpath.dirname(file_rel), "tools", ""]
        for base in bases:
            for suffix in (".py", "/__init__.py"):
                candidate = posixpath.normpath(posixpath.join(base, rel + suffix)) if base else posixpath.normpath(rel + suffix)
                if candidate in file_set:
                    resolved.add(candidate)
                    break
    return sorted(symbols), sorted(resolved)


def collect_files(roots: list[str]) -> list[str]:
    files: list[str] = []
    for root in roots:
        root_path = ROOT / root
        if not root_path.exists():
            continue
        for path in root_path.rglob("*"):
            if not path.is_file():
                continue
            if path.suffix.lower() not in EXTENSIONS:
                continue
            if any(part.startswith(".") or part in ("__pycache__", "build", "node_modules") for part in path.parts):
                continue
            files.append(path.relative_to(ROOT).as_posix())
    return sorted(set(files))


def parse_file(rel: str, file_set: set[str], roots: list[str]) -> tuple[list[str], list[str]]:
    path = ROOT / rel
    try:
        source = path.read_bytes()
    except OSError:
        return [], []
    lang = EXTENSIONS[path.suffix.lower()]
    if lang == "python":
        parser = Parser(PY)
        tree = parser.parse(source)
        py_symbols, py_imports = extract_python_info(source, tree, rel, file_set)
        return py_imports, py_symbols
    parser = Parser(C_LANG if lang == "c" else CPP)
    tree = parser.parse(source)
    return extract_cpp_includes(source, tree, rel, file_set, roots), extract_cpp_symbols(source, tree)


def main() -> int:
    arg_parser = argparse.ArgumentParser(description="Genera .context/deps.json con tree-sitter")
    arg_parser.add_argument("--output", default=".context/deps.json", help="Ruta de salida relativa a la raíz")
    arg_parser.add_argument("--roots", nargs="*", default=DEFAULT_ROOTS, help="Carpetas a indexar")
    args = arg_parser.parse_args()

    files = collect_files(args.roots)
    file_set = set(files)
    deps: dict[str, dict[str, list[str]]] = {}
    for rel in files:
        imports, symbols = parse_file(rel, file_set, args.roots)
        deps[rel] = {"imports": imports, "importedBy": [], "symbols": symbols}

    for rel, entry in deps.items():
        for imported in entry["imports"]:
            if imported in deps:
                deps[imported]["importedBy"].append(rel)
    for entry in deps.values():
        entry["importedBy"] = sorted(set(entry["importedBy"]))

    out_path = ROOT / args.output
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", encoding="utf-8") as handle:
        json.dump(deps, handle, ensure_ascii=False, indent=2, sort_keys=True)
        handle.write("\n")
    print(f"deps.json: {len(deps)} archivos -> {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
