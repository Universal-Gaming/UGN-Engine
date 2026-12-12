#!/usr/bin/env python3
"""Build the static editor wiki from reviewed HTML sections. Standard library only."""
import argparse
import html
import json
import re
from html.parser import HTMLParser
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'docs'
SOURCE = ROOT / 'docs-source'
BASE = 'https://universal-gaming.github.io/UGN-Engine/'
RELEASE = '0.1.0-preview.3'
# Package and starter references use the Preview 3 build source commit.
REVISION = '59eed3c3ca97c3a97c2772fa6fb2b7e768ffd05e'

PAGES = [
 ('Start here', 'index', 'UGN Editor Wiki', 'A practical guide to your first projects, the editor workspace, and the tools behind your games.'),
 ('Start here', 'installation', 'Download & install', 'Get the Windows preview onto your PC, launch it, and keep your projects safe when updating.'),
 ('Start here', 'projects', 'Create & manage projects', 'Choose a template, set up a project, save your work, and open it again.'),
 ('Start here', 'workspace', 'Meet the editor', 'Find your way around the scene tree, viewport, FileSystem, Inspector, and bottom panels.'),
 ('Build your first game', 'starter-projects', 'Play & edit the starter games', 'Choose Cosmic Collector (2D) or Orbital Course (3D) in New project, edit your game, and export a Windows build.'),
 ('Build your first game', 'first-3d-project', 'Your first 3D project', 'Start with a playable template, explore its scene, and change your first level.'),
 ('Build your first game', 'first-2d-scene', 'Your first 2D scene', 'Create a small 2D scene with a visible sprite and learn the save-and-run loop.'),
 ('Build your first game', 'scenes', 'Scenes & entities', 'Organize a world into entities and reusable scenes, with predictable transforms and saved resources.'),
 ('Create & design', 'assets', 'Import & organize assets', 'Bring images, models, sounds, and fonts into a project and manage their import settings.'),
 ('Create & design', 'materials-lighting', 'Materials, cameras & lighting', 'Give 3D objects a surface, light your scene, and choose the camera that the player sees.'),
 ('Create & design', 'physics', 'Physics & collisions', 'Give solid objects collision shapes and understand the difference between appearance and physical behavior.'),
 ('Create & design', 'animation-audio', 'Animation & audio', 'Animate properties on a timeline and add sound through players and audio buses.'),
 ('Create & design', 'user-interface', 'Build a user interface', 'Lay out text, buttons, and panels with controls, anchors, and containers.'),
 ('Add behavior', 'graph-scripting', 'Graph scripting', 'Understand the native graph editor, work with graph resources, and learn the current preview limits.'),
 ('Add behavior', 'input-playtesting', 'Input & playtesting', 'Set up input actions, run a project or scene, and use Output and Debugger to investigate behavior.'),
 ('Share & maintain', 'exporting', 'Exporting games', 'Use the included Windows export runtimes to turn a saved project into a standalone game.'),
 ('Share & maintain', 'team-workflow', 'Working as a team', 'Use small practice projects, consistent folders, backups, and clear reports to improve the editor together.'),
 ('Reference', 'troubleshooting', 'Troubleshooting', 'Work through launch, rendering, import, scene, input, and export problems with useful diagnostics.'),
 ('Reference', 'shortcuts', 'Keyboard shortcuts', 'Windows shortcuts for the editor, viewport, scene editing, and play controls.'),
 ('Reference', 'reference', 'Files, versions & reference', 'A glossary, project-file reference, release scope, and the source references behind this guide.'),
]

class Extract(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.text = []
    def handle_data(self, value):
        self.text.append(value)


def plain(value):
    p = Extract(); p.feed(value)
    return re.sub(r'\s+', ' ', ' '.join(p.text)).strip()


def e(value):
    return html.escape(value, quote=True)


def nav(slug):
    groups = []
    current = None
    for group, key, title, _ in PAGES:
        if group != current:
            if current is not None: groups.append('</ul></section>')
            groups.append(f'<section class="nav-group"><h2>{e(group)}</h2><ul>')
            current = group
        selected = ' aria-current="page"' if key == slug else ''
        href = 'index.html' if key == 'index' else f'{key}.html'
        groups.append(f'<li><a href="{href}"{selected}>{e(title)}</a></li>')
    groups.append('</ul></section>')
    return '\n'.join(groups)


def build(check=False):
    outputs = {}
    index = []
    for pos, (group, slug, title, description) in enumerate(PAGES):
        body = (SOURCE / f'{slug}.html').read_text(encoding='utf-8').strip()
        if '<h1' in body:
            raise ValueError(f'{slug}: content must start at h2; template supplies h1')
        ids = set()
        headings = []
        def heading(m):
            label = plain(m.group(1))
            ident = re.sub('[^a-z0-9]+', '-', label.lower()).strip('-')
            candidate, suffix = ident, 2
            while candidate in ids:
                candidate = f'{ident}-{suffix}'; suffix += 1
            ids.add(candidate)
            headings.append((candidate, label))
            return f'<h2 id="{candidate}">{m.group(1)}<a class="heading-link" href="#{candidate}" aria-label="Link to {e(label)}">#</a></h2>'
        body = re.sub(r'<h2>(.*?)</h2>', heading, body, flags=re.S)
        toc = ''.join(f'<li><a href="#{ident}">{e(label)}</a></li>' for ident,label in headings)
        pager = []
        for offset, label in ((-1, 'Previous guide'), (1, 'Next guide')):
            n = pos + offset
            if 0 <= n < len(PAGES):
                target = PAGES[n]
                pager.append(f'<a href="{target[1]}.html"><span>{label}</span><strong>{e(target[2])} {"→" if offset == 1 else ""}</strong></a>')
        url = BASE + 'docs/' + ('' if slug == 'index' else f'{slug}.html')
        words = len(plain(body).split())
        minutes = max(2, round(words/180))
        schema = json.dumps({'@context':'https://schema.org','@type':'TechArticle','headline':title,'description':description,'url':url,'inLanguage':'en','version':RELEASE,'publisher':{'@type':'Organization','name':'Universal Gaming Network'}}, ensure_ascii=False).replace('</', '<\\/')
        output = f'''<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#0a0d1b">
<title>{e(title)} · UGN Editor Wiki</title>
<meta name="description" content="{e(description)}">
<link rel="canonical" href="{url}">
<meta property="og:type" content="article">
<meta property="og:title" content="{e(title)} · UGN Editor Wiki">
<meta property="og:description" content="{e(description)}">
<meta property="og:url" content="{url}">
<meta property="og:image" content="{BASE}social-preview.png">
<link rel="icon" href="../favicon.svg" type="image/svg+xml">
<link rel="stylesheet" href="wiki.css">
<script src="wiki.js" defer></script>
<script type="application/ld+json">{schema}</script>
</head>
<body>
<a class="skip-link" href="#main">Skip to guide</a>
<header class="wiki-header">
<a class="wiki-brand" href="../" aria-label="UGN Editor home"><img src="../favicon.svg" width="32" height="32" alt=""><strong>UGN<span>EDITOR</span></strong></a>
<a class="wiki-name" href="index.html">Wiki</a>
<button class="search-open" type="button" data-open-search><svg viewBox="0 0 24 24" width="18" height="18" fill="none" stroke="currentColor" stroke-width="1.8" aria-hidden="true"><circle cx="10.5" cy="10.5" r="6.5"/><path d="m16 16 5 5"/></svg><span>Search the wiki</span><kbd>Ctrl K</kbd></button>
<nav aria-label="Website"><a class="home-link" href="../">Editor</a><a class="download-link" href="../#downloads">Download <span aria-hidden="true">↗</span></a></nav>
<button class="nav-toggle" type="button" aria-expanded="false" aria-controls="wiki-sidebar">Topics <span aria-hidden="true">☰</span></button>
</header>
<div class="wiki-layout">
<aside class="wiki-sidebar" id="wiki-sidebar" aria-label="Wiki topics">
<div class="version-label"><span class="version-dot"></span>Windows preview<span>{RELEASE}</span></div>
<nav aria-label="Documentation">{nav(slug)}</nav>
<a class="sidebar-help" href="team-workflow.html#report-a-problem">Help improve the editor <span aria-hidden="true">↗</span></a>
</aside>
<main class="wiki-main" id="main">
<div class="breadcrumb"><a href="../">UGN Editor</a><span aria-hidden="true">/</span><a href="index.html">Wiki</a><span aria-hidden="true">/</span><span>{e(group)}</span></div>
<article>
<header class="article-header"><p class="eyebrow">{e(group)}</p><h1>{e(title)}</h1><p class="article-description">{e(description)}</p><div class="article-meta"><span>Preview 3 guide</span><span>{minutes} min read</span><button class="print-button" type="button" data-print>Print / save PDF</button></div></header>
<div class="article-content">{body}</div>
<footer class="article-footer"><p>Written for UGN Engine <strong>{RELEASE}</strong>, built on the inherited 2.0 core with complete 2D and 3D game templates in New project. Check the release manifest for automated results and <a href="reference.html#what-has-been-verified">verification scope</a>.</p><nav class="page-navigation" aria-label="Guide sequence">{''.join(pager)}</nav></footer>
</article>
<footer class="wiki-footer"><span>© 2026 Universal Gaming Network</span><a href="../">Editor home</a><a href="https://github.com/Universal-Gaming/UGN-Engine/blob/{REVISION}/LICENSE.md">License &amp; attribution</a></footer>
</main>
<aside class="page-outline" aria-label="On this page"><p>On this page</p><ol>{toc}</ol><a href="#main" class="back-to-top">Back to top ↑</a></aside>
</div>
<dialog class="search-dialog" aria-labelledby="search-title">
<div class="search-heading"><h2 id="search-title">Search the wiki</h2><button type="button" data-close-search aria-label="Close search">Esc <span aria-hidden="true">×</span></button></div>
<label class="search-label" for="wiki-search">Find a topic, tool, shortcut, or problem</label>
<input id="wiki-search" type="search" placeholder="Try: first project, collision, F5…" autocomplete="off" spellcheck="false">
<p id="search-status" class="search-status" role="status" aria-live="polite">Start typing to search all guides.</p>
<ul class="search-results" id="search-results"></ul>
<div class="search-hint">Search stays in your browser. <a href="index.html#browse-the-manual">Browse all topics</a></div>
</dialog>
</body>
</html>'''
        outputs[OUT / f'{slug}.html'] = output + '\n'
        index.append({'title':title, 'group':group,'url':f'{slug}.html','description':description,'text':plain(body),'headings':[{'id':i,'title':t} for i,t in headings]})
    outputs[OUT / 'search-index.json'] = json.dumps(index, ensure_ascii=False, separators=(',', ':')) + '\n'
    urls = [BASE, BASE+'getting-started.html'] + [BASE+'docs/'+('' if p[1]=='index' else p[1]+'.html') for p in PAGES]
    outputs[ROOT/'sitemap.xml'] = '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' + ''.join(f'  <url><loc>{u}</loc></url>\n' for u in urls) + '</urlset>\n'
    failures = []
    for path, value in outputs.items():
        if check:
            if not path.exists() or path.read_text(encoding='utf-8') != value: failures.append(str(path.relative_to(ROOT)))
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(value,encoding='utf-8')
    if failures:
        raise SystemExit('Regenerate wiki: '+', '.join(failures))
    print(f'{"Checked" if check else "Built"} {len(PAGES)} wiki pages and local search index.')

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    build(parser.parse_args().check)
