"""Process boundary for loading optional user plugins."""
import importlib.util
import contextlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import sys
import urllib.request
import zipfile
import uuid

from educode.plugin import Plugin

root = Path(sys.argv[1]).resolve()
root.mkdir(parents=True, exist_ok=True)
action = sys.argv[2]


def load(folder):
    manifest = json.loads((folder / 'plugin.json').read_text(encoding='utf-8'))
    if not isinstance(manifest, dict):
        raise ValueError('plugin.json must contain an object')
    ident = str(manifest.get('id', ''))
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_.-]{0,127}', ident):
        raise ValueError('Invalid plugin id; use letters, digits, dot, underscore or hyphen')
    api_version = int(manifest.get('apiVersion', 1))
    if api_version not in (1, 2):
        raise ValueError('Unsupported apiVersion: ' + str(api_version))
    obj = Plugin(ident, manifest.get('name', ident), manifest.get('version', '1.0'),
                 manifest.get('description', ''))
    entry = folder / manifest.get('entry', 'plugin.py')
    if not entry.resolve().is_relative_to(folder.resolve()):
        raise ValueError('Plugin entry is outside plugin directory')
    spec = importlib.util.spec_from_file_location('educode_user_plugin_' + folder.name, entry)
    if not entry.is_file() or spec is None or spec.loader is None:
        raise ValueError('Plugin entry file not found')
    module = importlib.util.module_from_spec(spec)
    output = io.StringIO()
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
        spec.loader.exec_module(module)
        if not callable(getattr(module, 'register', None)):
            raise ValueError('Plugin must define register(plugin)')
        module.register(obj)
    return obj, module, manifest, output.getvalue()[-4000:]


def state():
    path = root / 'state.json'
    return json.loads(path.read_text(encoding='utf-8')) if path.exists() else {}


def save_state(data):
    target = root / 'state.json'
    temporary = root / 'state.json.tmp'
    temporary.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding='utf-8')
    temporary.replace(target)


def folder_for(installation_id):
    folder = (root / installation_id).resolve()
    if folder.parent != root or not (folder / 'plugin.json').is_file():
        raise ValueError('Plugin installation not found')
    return folder


def copy_install(folder):
    obj, _, _, _ = load(folder)
    total = sum(path.stat().st_size for path in folder.rglob('*') if path.is_file())
    if total > 20_000_000:
        raise ValueError('Plugin exceeds 20 MB')
    existing = None
    for candidate in root.iterdir():
        manifest_path = candidate / 'plugin.json'
        if candidate.is_dir() and manifest_path.is_file():
            try:
                if json.loads(manifest_path.read_text(encoding='utf-8')).get('id') == obj.id:
                    existing = candidate
                    break
            except (OSError, ValueError):
                pass
    if existing is not None:
        staging = root / ('.update-' + uuid.uuid4().hex)
        backup = root / ('.backup-' + uuid.uuid4().hex)
        shutil.copytree(folder, staging)
        load(staging)
        existing.rename(backup)
        try:
            staging.rename(existing)
        except Exception:
            backup.rename(existing)
            raise
        shutil.rmtree(backup, ignore_errors=True)
        return {'ok': True, 'id': existing.name, 'manifestId': obj.id, 'updated': True}
    installation_id = uuid.uuid4().hex
    target = root / installation_id
    shutil.copytree(folder, target)
    return {'ok': True, 'id': installation_id, 'manifestId': obj.id}


try:
    if action == 'list':
        disabled = state()
        plugins = []
        for folder in sorted(root.iterdir()):
            if not folder.is_dir() or not (folder / 'plugin.json').exists():
                continue
            try:
                manifest = json.loads((folder / 'plugin.json').read_text(encoding='utf-8'))
                row = {'id': folder.name, 'manifestId': manifest['id'],
                       'name': manifest.get('name', manifest['id']),
                       'version': manifest.get('version', '1.0'), 'enabled': disabled.get(folder.name, True)}
                if row['enabled']:
                    obj, _, loaded_manifest, load_log = load(folder)
                    for setting in obj.settings:
                        setting['key'] = folder.name + ':' + setting['key']
                    for language in obj.languages:
                        language['id'] = folder.name + '_' + language['id']
                    if obj.sidebar:
                        html = (folder / obj.sidebar['html']).resolve()
                        if not html.is_relative_to(folder.resolve()) or not html.is_file():
                            raise ValueError('Invalid sidebar HTML')
                        obj.sidebar['url'] = html.as_uri()
                    row.update(settings=obj.settings, search=obj.search, contextMenu=obj.context_menu,
                               sidebar=obj.sidebar, languages=obj.languages, translations=obj.translations,
                               description=obj.description, apiVersion=loaded_manifest.get('apiVersion', 1),
                               vendor=loaded_manifest.get('vendor', ''), homepage=loaded_manifest.get('homepage', ''),
                               log=load_log,
                               capabilities={'settings': len(obj.settings), 'actions': len(obj.search)+len(obj.context_menu),
                                             'sidebar': bool(obj.sidebar), 'languages': len(obj.languages)})
                plugins.append(row)
            except Exception as exc:
                plugins.append({'id': folder.name, 'name': folder.name, 'enabled': False, 'error': str(exc)})
        print(json.dumps(plugins, ensure_ascii=False))
    elif action == 'install':
        source = sys.argv[3]
        if source.startswith(('https://', 'http://')):
            with urllib.request.urlopen(source, timeout=20) as response:
                data = response.read(5_000_001)
            if len(data) > 5_000_000:
                raise ValueError('Download exceeds 5 MB')
            import io
            archive = zipfile.ZipFile(io.BytesIO(data))
            if sum(item.file_size for item in archive.infolist()) > 20_000_000:
                raise ValueError('Unpacked plugin exceeds 20 MB')
            import tempfile
            with tempfile.TemporaryDirectory() as temporary:
                temp = Path(temporary)
                for item in archive.infolist():
                    dest = (temp / item.filename).resolve()
                    if not dest.is_relative_to(temp.resolve()):
                        raise ValueError('Unsafe archive path')
                    archive.extract(item, temp)
                candidates = list(temp.rglob('plugin.json'))
                if len(candidates) != 1:
                    raise ValueError('Archive must contain one plugin.json')
                folder = candidates[0].parent
                print(json.dumps(copy_install(folder)))
        else:
            path = Path(source).resolve()
            folder = path if path.is_dir() else path.parent
            print(json.dumps(copy_install(folder)))
    elif action == 'toggle':
        ident, enabled = sys.argv[3], sys.argv[4] == '1'
        folder_for(ident)
        data = state(); data[ident] = enabled; save_state(data)
        print(json.dumps({'ok': True}))
    elif action == 'remove':
        ident = sys.argv[3]
        folder = folder_for(ident)
        shutil.rmtree(folder)
        data = state(); data.pop(ident, None); save_state(data)
        print(json.dumps({'ok': True}))
    elif action == 'run':
        ident, command = sys.argv[3:5]
        folder = folder_for(ident)
        if not state().get(ident, True):
            raise ValueError('Plugin disabled')
        _, module, _, load_log = load(folder)
        context = json.loads(sys.argv[5])
        prefix = ident + ':'
        context['settings'] = {key[len(prefix):]: value for key, value in context.get('settings', {}).items()
                               if key.startswith(prefix)}
        runner = getattr(module, 'run', None)
        if not callable(runner):
            raise ValueError('Plugin does not define run(command, context)')
        command_log = io.StringIO()
        with contextlib.redirect_stdout(command_log), contextlib.redirect_stderr(command_log):
            result = runner(command, context)
        print(json.dumps({'ok': True, 'result': result, 'log': (load_log + command_log.getvalue())[-8000:]}, ensure_ascii=False))
except Exception as exc:
    print(json.dumps({'ok': False, 'error': str(exc)}, ensure_ascii=False))
    sys.exit(1)
