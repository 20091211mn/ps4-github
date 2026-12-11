# Builds offline API responses for the host test from a local checkout (no network needed).
import json, os, sys, hashlib
src = sys.argv[1]; repo = '20091211mn/war'; out = 'fixtures'; os.makedirs(out, exist_ok=True)
idx = []
def put(url, body):
    name = hashlib.md5(url.encode()).hexdigest()[:12] + '.dat'
    open(os.path.join(out, name), 'wb').write(body if isinstance(body, bytes) else body.encode())
    idx.append(url + '\t' + name)
def repoObj(name, desc, lang, stars, fork=False):
    return {"name": name.split('/')[1], "full_name": name, "description": desc, "language": lang, "stargazers_count": stars, "fork": fork}
put('https://api.github.com/users/20091211mn/repos?sort=updated&per_page=100', json.dumps([
    repoObj(repo, 'حرب فرق 3D (أحمر ضد أزرق) — Godot + PS4', 'GDScript', 12),
    repoObj('20091211mn/war3d', 'Warzone 3D prototype', 'C++', 3),
    repoObj('20091211mn/ps4-github', 'RepoView: GitHub browser for PS4', 'C++', 0)]))
put('https://api.github.com/search/repositories?q=stars:%3E100000&sort=stars&order=desc&per_page=60', json.dumps({"items": [
    repoObj('freeCodeCamp/freeCodeCamp', 'freeCodeCamp.org\'s open-source codebase and curriculum. Learn math, programming, and computer science for free.', 'TypeScript', 420000),
    repoObj('torvalds/linux', 'Linux kernel source tree', 'C', 190000),
    repoObj('godotengine/godot', 'Godot Engine – Multi-platform 2D and 3D game engine', 'C++', 95000),
    repoObj('microsoft/vscode', 'Visual Studio Code', 'TypeScript', 170000),
    repoObj('facebook/react', 'The library for web and native user interfaces.', 'JavaScript', 235000),
    repoObj('python/cpython', 'The Python programming language', 'Python', 65000),
    repoObj('rust-lang/rust', 'Empowering everyone to build reliable and efficient software.', 'Rust', 100000),
    repoObj('golang/go', 'The Go programming language', 'Go', 125000),
    repoObj('someone/fork-of-x', None, None, 120000, True)]}))
put('https://api.github.com/repos/' + repo, json.dumps({"description": "حرب فرق 3D (أحمر ضد أزرق) — Godot + PS4", "stargazers_count": 12, "forks_count": 2, "open_issues_count": 0, "language": "GDScript", "default_branch": "main", "license": None}))
def listing(path):
    full = os.path.join(src, path); arr = []
    for n in sorted(os.listdir(full)):
        if n == '.git': continue
        p = (path + '/' + n) if path else n; fp = os.path.join(full, n)
        if os.path.isdir(fp): arr.append({"name": n, "path": p, "type": "dir"})
        else:
            dl = 'https://raw.githubusercontent.com/%s/main/%s' % (repo, p)
            arr.append({"name": n, "path": p, "type": "file", "size": os.path.getsize(fp), "download_url": dl})
            if os.path.getsize(fp) < 3 * 1024 * 1024: put(dl, open(fp, 'rb').read())
    return arr
def enc(p):
    from urllib.parse import quote
    return quote(p, safe='/-_.~')
for path in ['', 'native', 'native/src', 'godot', 'godot/scripts', 'tools', '.github', '.github/workflows', 'docs']:
    put('https://api.github.com/repos/%s/contents/%s' % (repo, enc(path)), json.dumps(listing(path)))
put('https://api.github.com/repos/%s/readme' % repo, open(os.path.join(src, 'README.md'), 'rb').read())
open(os.path.join(out, 'index.txt'), 'w').write('\n'.join(idx) + '\n')
print(len(idx), 'fixtures')
