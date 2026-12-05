"""Package operations for the active EduCode virtual environment."""
import json, sys, urllib.request, urllib.parse, urllib.error, os, re, tempfile, time, sqlite3, gzip

action = sys.argv[1]
sys.path.insert(0, os.path.join(os.path.dirname(__file__), 'vendor'))

def package_cache():
    cache = os.path.join(tempfile.gettempdir(), 'educode-pypi-names.txt')
    if not os.path.exists(cache) or time.time() - os.path.getmtime(cache) > 7 * 24 * 3600:
        lock = cache + '.lock'
        owner = False
        try:
            descriptor = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
            os.close(descriptor)
            owner = True
        except FileExistsError:
            if os.path.exists(lock) and time.time() - os.path.getmtime(lock) > 60:
                try: os.remove(lock)
                except OSError: pass
                return package_cache()
            deadline = time.time() + 50
            while time.time() < deadline and not os.path.exists(cache):
                time.sleep(.15)
            if not os.path.exists(cache):
                try: os.remove(lock)
                except OSError: pass
                return package_cache()
        if owner:
            try:
                req = urllib.request.Request('https://pypi.org/simple/', headers={
                    'Accept':'application/vnd.pypi.simple.v1+json',
                    'Accept-Encoding': 'gzip',
                    'User-Agent':'EduCode/'+os.environ.get('EDUCODE_VERSION','dev')})
                with urllib.request.urlopen(req, timeout=45) as response:
                    payload = json.load(gzip.GzipFile(fileobj=response) if response.headers.get('Content-Encoding') == 'gzip' else response)
                names = [item['name'] for item in payload.get('projects', [])]
                temporary = cache + '.' + str(os.getpid()) + '.tmp'
                with open(temporary, 'w', encoding='utf-8') as file:
                    file.write('\n'.join(names))
                os.replace(temporary, cache)
            finally:
                try: os.remove(lock)
                except OSError: pass
    with open(cache, encoding='utf-8') as file:
        return file.read().splitlines()

def readable_description(text, content_type):
    """Render PyPI's declared format with maintained parsers, before presentation."""
    kind = (content_type or 'text/x-rst').lower()
    if 'markdown' in kind:
        return text, 'text/markdown'
    if 'rst' in kind:
        import io
        from docutils.core import publish_parts
        from docutils.writers.html5_polyglot import Writer
        parts = publish_parts(text, writer=Writer(), settings_overrides={
            'raw_enabled': False, 'file_insertion_enabled': False,
            'halt_level': 6, 'report_level': 5, 'warning_stream': io.StringIO(),
            'syntax_highlight': 'none'})
        body = re.sub(r'<(?:img|object)\b[^>]*>(?:.*?</object>)?', '', parts['html_body'], flags=re.I | re.S)
        return body, 'text/html'
    return text, content_type or 'text/plain'

def normalized_name(name):
    return re.sub(r'[-_.]+', '-', name.lower())

def catalog_index():
    return os.path.join(tempfile.gettempdir(), 'educode-pypi-search-v1.sqlite')

def build_catalog_index(names):
    """Build off the UI thread, then atomically publish a complete index."""
    target = catalog_index()
    source = os.path.join(tempfile.gettempdir(), 'educode-pypi-names.txt')
    if os.path.exists(target) and os.path.getmtime(target) >= os.path.getmtime(source):
        return
    temporary = target + '.' + str(os.getpid()) + '.tmp'
    connection = sqlite3.connect(temporary)
    try:
        connection.execute('CREATE TABLE names (name TEXT NOT NULL, normalized TEXT NOT NULL)')
        connection.executemany('INSERT INTO names VALUES (?, ?)', ((name, normalized_name(name)) for name in names))
        connection.execute('CREATE INDEX by_name ON names(normalized)')
        connection.execute("CREATE VIRTUAL TABLE fragments USING fts5(normalized, content='names', content_rowid='rowid', tokenize='trigram')")
        connection.execute("INSERT INTO fragments(fragments) VALUES ('rebuild')")
        connection.commit()
    finally:
        connection.close()
    os.replace(temporary, target)

def find_packages(query):
    needle = normalized_name(query)
    if os.path.exists(catalog_index()):
        try:
            with sqlite3.connect(catalog_index()) as connection:
                if len(needle) >= 3:
                    rows = connection.execute('SELECT name FROM names WHERE rowid IN (SELECT rowid FROM fragments WHERE fragments MATCH ?) ORDER BY normalized != ?, substr(normalized,1,?) != ?, length(name), normalized LIMIT 40',
                        ('"' + needle.replace('"', '""') + '"', needle, len(needle), needle))
                else:
                    rows = connection.execute('SELECT name FROM names WHERE normalized >= ? AND normalized < ? ORDER BY normalized != ?, length(name), normalized LIMIT 40', (needle, needle + '\uffff', needle))
                return [row[0] for row in rows]
        except sqlite3.DatabaseError:
            pass  # Older project Python builds may lack FTS5; retain working search.
    names = package_cache()
    matches = [name for name in names if needle in normalized_name(name)]
    matches.sort(key=lambda name: (normalized_name(name) != needle, not normalized_name(name).startswith(needle), len(name), name.lower()))
    return matches[:40]

def emit(value):
    print(json.dumps(value, ensure_ascii=False), flush=True)

try:
    if action == 'serve-search':
        for line in sys.stdin:
            query = json.loads(line).get('query', '')
            try:
                names = find_packages(query) if len(query) >= 2 else []
                emit({'query': query, 'items': [{'name': name, 'version': '', 'installed': False} for name in names]})
            except Exception as error:
                emit({'query': query, 'error': str(error)})
    elif action == 'info':
        name = sys.argv[2].strip()
        with urllib.request.urlopen('https://pypi.org/pypi/' + urllib.parse.quote(name) + '/json', timeout=12) as response:
            payload = json.load(response)
            data = payload['info']
        description = (data.get('description') or '')[:50000]
        description, content_type = readable_description(description, data.get('description_content_type'))
        versions = list(payload.get('releases', {}).keys())
        try:
            from packaging.version import Version
            versions.sort(key=Version, reverse=True)
        except Exception:
            versions.sort(reverse=True)
        emit({'name': data.get('name'), 'version': data.get('version'), 'summary': data.get('summary'),
              'description': description, 'descriptionContentType': content_type,
              'author': data.get('author') or data.get('maintainer'),
              'license': data.get('license'), 'home': data.get('project_url') or data.get('home_page'),
              'requiresPython': data.get('requires_python'), 'keywords': data.get('keywords'),
              'versions': versions[:200]})
    elif action == 'search':
        query = sys.argv[2].strip()
        if len(query) < 2: emit([]); sys.exit(0)
        matches = find_packages(query)
        out=[{'name':name,'version':'','summary':'Пакет из каталога PyPI','installed':False} for name in matches[:40]]
        emit(out[:40])
    elif action == 'catalog':
        names = package_cache()
        build_catalog_index(names)
        emit({'count': len(names), 'message': 'Каталог PyPI готов'})
    else: raise RuntimeError('Неизвестная операция.')
except Exception as error:
    emit({'error': str(error)[:4000]})
    sys.exit(1)
