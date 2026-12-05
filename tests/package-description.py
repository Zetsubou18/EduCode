"""Offline regression checks for the bundled README renderers."""
import ast
from pathlib import Path
import re
import sys
import unittest

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'tools' / 'vendor'))
tree = ast.parse((root / 'tools' / 'package-catalog.py').read_text(encoding='utf-8'))
function = next(node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name == 'readable_description')
scope = {'re': re}
exec(compile(ast.Module(body=[function], type_ignores=[]), 'package-catalog.py', 'exec'), scope)
render = scope['readable_description']

class Descriptions(unittest.TestCase):
    def test_markdown_passed_to_shared_renderer(self):
        source = '# Title\n\nUseful ![badge](https://example.com/badge) text\n\n| A | B |\n|---|---|\n| 1 | 2 |'
        self.assertEqual(render(source, 'text/markdown; charset=UTF-8'), (source, 'text/markdown'))

    def test_legacy_rst(self):
        for kind in (None, 'text/x-rst'):
            html, actual = render('Title\n=====\n\nA **bold** description.', kind)
            self.assertEqual(actual, 'text/html')
            self.assertIn('<strong>bold</strong>', html)

    def test_plain_text(self):
        text = 'Do not interpret **this**.'
        self.assertEqual(render(text, 'text/plain'), (text, 'text/plain'))

if __name__ == '__main__':
    unittest.main()
