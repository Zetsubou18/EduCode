"""Exercise the real catalog index without accessing the network or user cache."""
import ast
import os
from pathlib import Path
import re
import sqlite3
import tempfile
from types import SimpleNamespace
import unittest

source = Path(__file__).resolve().parents[1] / 'tools' / 'package-catalog.py'
tree = ast.parse(source.read_text(encoding='utf-8'))
functions = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in
             ('normalized_name', 'catalog_index', 'build_catalog_index', 'find_packages')]

class Search(unittest.TestCase):
    def test_rank_normalization_and_substrings(self):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, 'educode-pypi-names.txt').write_text('fixture', encoding='utf-8')
            scope = dict(os=os, re=re, sqlite3=sqlite3, tempfile=SimpleNamespace(gettempdir=lambda: folder))
            exec(compile(ast.Module(body=functions, type_ignores=[]), str(source), 'exec'), scope)
            scope['build_catalog_index'](['colorama-EX', 'my-colorama', 'colorama', 'colorama-rs', 'some_package', 'PyQt5'])
            search = scope['find_packages']
            self.assertEqual(search('colorama'), ['colorama', 'colorama-EX', 'colorama-rs', 'my-colorama'])
            self.assertEqual(search('SOME.PACKAGE'), ['some_package'])
            self.assertEqual(search('orama')[0], 'colorama')
            self.assertEqual(search('py'), ['PyQt5'])
            self.assertEqual(search('"; DROP TABLE names; --'), [])
            self.assertEqual(search('colorama')[0], 'colorama')

if __name__ == '__main__':
    unittest.main()
