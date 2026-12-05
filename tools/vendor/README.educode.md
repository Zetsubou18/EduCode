# Bundled README parsers

The Windows bundle includes pure Python helpers without installing IDE dependencies
into the user's project environment.

- Docutils 0.22.4: https://docutils.sourceforge.io/ (see bundled COPYING/licenses)
- packaging 26.0: https://github.com/pypa/packaging (Apache-2.0 / BSD-2-Clause)

Original package licenses and metadata are retained in the distribution directories.
Markdown is rendered only by the shared browser renderer (`web/readme.js`), using
markdown-it and DOMPurify from package-lock.json. There is no Python Markdown parser.
reStructuredText disables raw directives and file insertion. Explicit text/plain remains plain text; missing PyPI
Description-Content-Type follows the legacy reStructuredText convention.

Offline checks: `python tests/package-description.py` and `python tests/package-search.py`.
