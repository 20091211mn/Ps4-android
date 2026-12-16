# Builds offline API responses for the host test from a local checkout (no network needed).
import json, os, sys, hashlib
src = sys.argv[1]; repo = '20091211mn/war'; out = 'fixtures'; os.makedirs(out, exist_ok=True)
idx = []
def put(url, body):
    name = hashlib.md5((url + str(len(idx))).encode()).hexdigest()[:12] + '.dat'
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
put('https://api.github.com/repos/' + repo, json.dumps({"description": "حرب فرق 3D (أحمر ضد أزرق) — Godot + PS4", "stargazers_count": 12, "forks_count": 2, "subscribers_count": 3, "open_issues_count": 0, "language": "GDScript", "default_branch": "main", "license": None}))
def enc(p):
    from urllib.parse import quote
    return quote(p, safe='/-_.~')
def listing(path):
    full = os.path.join(src, path); arr = []
    for n in sorted(os.listdir(full)):
        if n == '.git': continue
        p = (path + '/' + n) if path else n; fp = os.path.join(full, n)
        if os.path.isdir(fp): arr.append({"name": n, "path": p, "type": "dir"})
        else:
            dl = 'https://raw.githubusercontent.com/%s/main/%s' % (repo, p)
            arr.append({"name": n, "path": p, "type": "file", "size": os.path.getsize(fp), "download_url": dl, "sha": hashlib.sha1(p.encode()).hexdigest()})
            if os.path.getsize(fp) < 3 * 1024 * 1024: put('https://api.github.com/repos/%s/contents/%s' % (repo, enc(p)), open(fp, 'rb').read())
    return arr
def enc(p):
    from urllib.parse import quote
    return quote(p, safe='/-_.~')
for path in ['', 'native', 'native/src', 'godot', 'godot/scripts', 'tools', '.github', '.github/workflows', 'docs']:
    put('https://api.github.com/repos/%s/contents/%s' % (repo, enc(path)), json.dumps(listing(path)))
put('https://api.github.com/repos/%s/readme' % repo, open(os.path.join(src, 'README.md'), 'rb').read())
# ---- signed-in features ----
J=json.dumps; me='20091211mn'
put('https://api.github.com/user', J({"login": me, "name": "Mohamed", "bio": "PS4 homebrew dev", "company": None, "location": "Tripoli", "blog": "", "type": "User", "created_at": "2019-05-01T10:00:00Z", "public_repos": 3, "owned_private_repos": 1, "disk_usage": 51200, "followers": 12, "following": 7, "two_factor_authentication": True, "plan": {"name": "free", "space": 976562499, "private_repos": 10000, "collaborators": 0}}))
put('PATCH https://api.github.com/user', J({"login": me, "name": "Mohamed A", "bio": "PS4 homebrew dev", "location": "Tripoli", "public_repos": 3, "followers": 12, "following": 7, "plan": {"name": "free"}}))
put('PUT https://api.github.com/notifications', '')
put('https://api.github.com/user/emails', J([{"email": "me@example.com", "primary": True, "verified": True, "visibility": "private"}]))
put('https://api.github.com/user/keys', J([{"title": "laptop", "key": "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAIabcdefghijklmnop"}]))
put('https://api.github.com/user/gpg_keys', J([]))
put('https://api.github.com/user/orgs', J([{"login": "my-org", "description": "Team org"}]))
put('https://api.github.com/user/starred?per_page=100', json.dumps([repoObj('torvalds/linux', 'Linux kernel source tree', 'C', 190000), repoObj('godotengine/godot', 'Godot Engine', 'C++', 95000)]))
put('https://api.github.com/issues?filter=assigned&state=open&per_page=50', json.dumps([{"number": 7, "title": "Crash on start", "created_at": "2026-12-10T10:00:00Z", "repository": {"full_name": "20091211mn/war"}}, {"number": 3, "title": "Add dark mode", "created_at": "2026-12-01T10:00:00Z", "pull_request": {}, "repository": {"full_name": "20091211mn/ps4-github"}}]))
put('https://api.github.com/notifications?per_page=50', json.dumps([{"unread": True, "updated_at": "2026-12-14T10:00:00Z", "repository": {"full_name": "20091211mn/war"}, "subject": {"title": "Crash on start", "type": "Issue", "url": "https://api.github.com/repos/20091211mn/war/issues/7"}}, {"unread": False, "updated_at": "2026-12-12T10:00:00Z", "repository": {"full_name": "a/b"}, "subject": {"title": "Release v2", "type": "Release", "url": "https://api.github.com/repos/a/b/releases/9"}}]))
put('https://api.github.com/repos/20091211mn/ps4-github/releases/tags/latest', json.dumps({"name": "RepoView build 9", "body": "Home page redesign"}))
put('https://api.github.com/user/repos?sort=updated&per_page=100&affiliation=owner,collaborator', J([
    repoObj(repo, 'حرب فرق 3D (أحمر ضد أزرق) — Godot + PS4', 'GDScript', 12), dict(repoObj(me+'/secret-notes', 'private notes', 'Markdown', 0), private=True),
    repoObj(me+'/ps4-github', 'RepoView: GitHub client for PS4', 'C++', 1)]))
put('POST https://github.com/login/device/code', J({"device_code": "dev123", "user_code": "WDJB-MJHT", "verification_uri": "https://github.com/login/device", "expires_in": 899, "interval": 5}))
put('POST https://github.com/login/oauth/access_token', J({"error": "authorization_pending"}))
put('POST https://github.com/login/oauth/access_token', J({"access_token": "gho_testtoken", "token_type": "bearer", "scope": "repo,workflow"}))
u=lambda l: {"login": l}
issues=[{"number": 7, "title": "الطائرة تختفي لما تدخل الخريطة 9", "state": "open", "user": u("ahmed-ly"), "created_at": "2026-12-10T19:20:00Z", "comments": 2, "pull_request": None},
        {"number": 6, "title": "Add PS4 rumble when hit", "state": "open", "user": u(me), "created_at": "2026-12-08T10:02:00Z", "comments": 0},
        {"number": 5, "title": "PR: fix minimap", "state": "open", "user": u("x"), "created_at": "2026-12-01T10:02:00Z", "comments": 0, "pull_request": {"url": "x"}}]
put('https://api.github.com/repos/%s/issues?state=open&per_page=50' % repo, J(issues))
put('https://api.github.com/repos/%s/issues?state=closed&per_page=50' % repo, J([{"number": 3, "title": "Crash on start (fixed)", "state": "closed", "user": u(me), "created_at": "2026-11-20T08:00:00Z", "comments": 1}]))
iss={"number": 7, "title": "الطائرة تختفي لما تدخل الخريطة 9", "state": "open", "user": u("ahmed-ly"), "created_at": "2026-12-10T19:20:00Z",
     "body": "لما ندخل الخريطة رقم 9 الطائرة تختفي بعد 3 ثواني.\n\n- الجهاز: PS4 Slim\n- النسخة: 1.42\n\n```\nERR plane_id=3 out of bounds\n```"}
put('https://api.github.com/repos/%s/issues/7' % repo, J(iss))
put('https://api.github.com/repos/%s/issues/7/comments?per_page=100' % repo, J([{"user": u(me), "created_at": "2026-12-10T20:00:00Z", "body": "شكراً، نشوف فيها اليوم."}, {"user": u("ahmed-ly"), "created_at": "2026-12-10T21:00:00Z", "body": "Also happens on map 8 sometimes."}]))
put('https://api.github.com/repos/%s/issues/7/comments?per_page=100' % repo, J([{"user": u(me), "created_at": "2026-12-10T20:00:00Z", "body": "شكراً، نشوف فيها اليوم."}, {"user": u("ahmed-ly"), "created_at": "2026-12-10T21:00:00Z", "body": "Also happens on map 8 sometimes."}, {"user": u(me), "created_at": "2026-12-11T14:30:00Z", "body": "تم الإصلاح من البلايستيشن"}]))
put('POST https://api.github.com/repos/%s/issues/7/comments' % repo, J({"id": 1}))
put('PATCH https://api.github.com/repos/%s/issues/7' % repo, J(dict(iss, state="closed")))
put('POST https://api.github.com/repos/%s/issues' % repo, J({"number": 8}))
put('https://api.github.com/repos/%s/issues/8' % repo, J({"number": 8, "title": "test from ps4", "state": "open", "user": u(me), "created_at": "2026-12-11T14:40:00Z", "body": ""}))
put('https://api.github.com/repos/%s/issues/8/comments?per_page=100' % repo, J([]))
def run(i, title, st, c, name="Build PS4 PKG", br="main", ev="push", n=40):
    return {"actor": {"login": "20091211mn"}, "head_sha": "c6a0b74e9d1f2a3b4c5d6e7f8091a2b3c4d5e6f7", "run_started_at": "2026-12-11T12:00:00Z", "updated_at": "2026-12-11T12:05:05Z", "id": i, "display_title": title, "name": name, "status": st, "conclusion": c, "head_branch": br, "event": ev, "created_at": "2026-12-11T12:0%d:00Z" % (i % 10), "run_number": n}
put('https://api.github.com/repos/%s/actions/runs?per_page=30' % repo, J({"workflow_runs": [run(103, "Fix plane on map 9", "in_progress", None, n=42), run(102, "CI: gnu++17", "completed", "success", n=41), run(101, "Add RepoView", "completed", "failure", n=40), run(100, "Docs", "completed", "cancelled", "Godot export", n=12)]}))
put('https://api.github.com/repos/%s/actions/runs/101' % repo, J(run(101, "Add RepoView", "completed", "failure", n=40)))
step=lambda n, c: {"name": n, "status": "completed", "conclusion": c}
put('https://api.github.com/repos/%s/actions/runs/101/jobs?per_page=50' % repo, J({"jobs": [{"name": "pkg", "status": "completed", "conclusion": "failure", "started_at": "2026-12-11T12:00:10Z", "completed_at": "2026-12-11T12:03:31Z", "steps": [step("Set up job", "success"), step("Install deps", "success"), step("Host test", "success"), step("Download OpenOrbis toolchain", "success"), step("Build PKG (Piglet GPU)", "failure"), step("Upload artifact", "skipped")]}]}))
put('https://api.github.com/repos/%s/actions/runs/101/artifacts?per_page=30' % repo, J({"total_count": 3, "artifacts": [{"name": "Chess-Android", "size_in_bytes": 30199808, "expired": False}, {"name": "Chess-Windows", "size_in_bytes": 38591488, "expired": False}, {"name": "RepoView-PKG", "size_in_bytes": 6619136, "expired": True}]}))
put('https://api.github.com/repos/%s/commits?per_page=1' % repo, J([{"author": {"login": "20091211mn"}, "commit": {"message": "Android: declare Bluetooth permissions in the gradle manifest so the app\n\nlong body", "author": {"name": "x", "date": "2026-12-15T13:20:11Z"}}}]))
put('POST https://api.github.com/repos/%s/actions/runs/101/rerun-failed-jobs' % repo, J({}))
put('PUT https://api.github.com/repos/%s/contents/tools/make-lang.py' % repo, J({"content": {"sha": "newsha"}}))
put('https://api.github.com/repos/%s/pulls?state=open&per_page=50' % repo, json.dumps([{"number": 12, "title": "Add team balance", "state": "open", "draft": False, "merged_at": None, "created_at": "2026-12-12T10:00:00Z", "user": {"login": "ali"}, "head": {"ref": "balance"}, "base": {"ref": "main"}}, {"number": 11, "title": "WIP: new map", "state": "open", "draft": True, "merged_at": None, "created_at": "2026-12-10T10:00:00Z", "user": {"login": "sara"}, "head": {"ref": "map"}, "base": {"ref": "main"}}]))
put('https://api.github.com/repos/%s/pulls?state=closed&per_page=50' % repo, json.dumps([{"number": 9, "title": "Fix spawn", "state": "closed", "draft": False, "merged_at": "2026-12-01T10:00:00Z", "created_at": "2026-11-30T10:00:00Z", "user": {"login": "ali"}, "head": {"ref": "spawn"}, "base": {"ref": "main"}}]))
put('PUT https://api.github.com/user/starred/%s' % repo, '')
put('DELETE https://api.github.com/user/starred/%s' % repo, '')
put('PUT https://api.github.com/repos/%s/subscription' % repo, J({"subscribed": True}))
put('POST https://api.github.com/repos/%s/forks' % repo, J({"full_name": "20091211mn/war-fork"}))
put('POST https://api.github.com/user/repos', J({"full_name": "20091211mn/hello"}))
put('https://api.github.com/repos/20091211mn/hello', J({"description": None, "stargazers_count": 0, "forks_count": 0, "default_branch": "main"}))
put('https://api.github.com/repos/20091211mn/hello/contents/', J([]))
put('https://api.github.com/repos/%s/branches?per_page=100' % repo, json.dumps([{"name": "main", "commit": {"sha": "a1b2c3d4e5f6"}, "protected": False}, {"name": "dev", "commit": {"sha": "b2c3d4e5f6a1"}, "protected": False}]))
put('https://api.github.com/repos/%s/contents/?ref=dev' % repo, open(os.path.join(out, [l.split('\t')[1] for l in idx if l.split('\t')[0] == 'https://api.github.com/repos/%s/contents/' % repo][0])).read())
put('https://api.github.com/repos/%s/commits?per_page=1&sha=dev' % repo, json.dumps([{"author": {"login": "sara"}, "commit": {"message": "dev: wip", "author": {"name": "x", "date": "2026-12-14T10:00:00Z"}}}]))
put('https://api.github.com/repos/%s/commits?per_page=50' % repo, json.dumps([{"sha": "a1b2c3d4e5f6a7b8", "author": {"login": "20091211mn"}, "commit": {"message": "Android: declare Bluetooth permissions\n\nbody", "author": {"name": "x", "date": "2026-12-15T13:20:11Z"}}}, {"sha": "c3d4e5f6a7b8a1b2", "author": {"login": "ali"}, "commit": {"message": "Fix spawn points", "author": {"name": "x", "date": "2026-12-12T09:00:00Z"}}}]))
put('https://api.github.com/repos/%s/commits/a1b2c3d4e5f6a7b8' % repo, json.dumps({"sha": "a1b2c3d4e5f6a7b8", "author": {"login": "20091211mn"}, "commit": {"message": "Android: declare Bluetooth permissions\n\nbody", "author": {"name": "x", "date": "2026-12-15T13:20:11Z"}}, "stats": {"additions": 2, "deletions": 1}, "files": [{"filename": "app/AndroidManifest.xml", "status": "modified", "additions": 2, "deletions": 1, "patch": "@@ -1,3 +1,4 @@\n <manifest>\n-old line\n+new line\n+another"}]}))
put('https://api.github.com/search/code?per_page=30&q=spawn+repo:%s' % repo, json.dumps({"items": [{"name": "spawn.gd", "path": "godot/spawn.gd", "sha": "abc123"}]}))
put('https://api.github.com/repos/%s/zipball/main' % repo, 'PK\x03\x04fakezip')
open(os.path.join(out, 'index.txt'), 'w').write('\n'.join(idx) + '\n')
print(len(idx), 'fixtures')
