#!/usr/bin/env python3
"""Check the published static site's internal links, fragments, and image labels."""
import posixpath
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parent
BASE = '/UGN-Engine/'

class Page(HTMLParser):
    def __init__(self, file):
        super().__init__(convert_charrefs=True)
        self.file = file
        self.ids = set()
        self.links = []
        self.errors = []
        self.headings = 0
    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        ident = a.get('id')
        if ident:
            if ident in self.ids: self.errors.append(f'duplicate id: {ident}')
            self.ids.add(ident)
        if tag == 'h1': self.headings += 1
        if tag == 'img' and 'alt' not in a: self.errors.append('image missing alt attribute')
        for attr in ('href', 'src'):
            if a.get(attr): self.links.append(a[attr])
        if tag == 'form' and a.get('action'): self.links.append(a['action'])

pages = {}
errors = []
for file in [*ROOT.glob('*.html'), *(ROOT/'docs').glob('*.html')]:
    p = Page(file)
    p.feed(file.read_text(encoding='utf-8'))
    if p.headings != 1: p.errors.append(f'expected one h1, got {p.headings}')
    for error in p.errors: errors.append(f'{file.relative_to(ROOT)}: {error}')
    pages[file.resolve()] = p
links_checked = 0
source_paths = set()
for file,p in pages.items():
    for raw in p.links:
        u = urlsplit(raw)
        if u.scheme or u.netloc:
            if u.netloc == 'github.com' and u.path.startswith('/Universal-Gaming/UGN-Engine/'):
                segments = u.path.split('/')
                if len(segments)>6 and segments[3] in ('blob','tree'):
                    source = REPO / '/'.join(segments[5:])
                    if not source.exists(): errors.append(f'{file.relative_to(ROOT)}: missing source reference {u.path}')
                    source_paths.add(str(source))
            continue
        path = unquote(u.path)
        fragment = unquote(u.fragment)
        if file == (ROOT/'index.html').resolve() and not path and fragment.startswith('wiki/'):
            parts = fragment.split('/')
            path = 'docs/' + parts[1] + '.html'
            fragment = parts[2] if len(parts) > 2 else ''
        if path.startswith(BASE): target = ROOT / path[len(BASE):]
        elif path.startswith('/'): continue  # Other origin-relative application routes.
        elif not path: target = file
        else: target = file.parent / path
        target = target.resolve()
        if target.is_dir(): target = target / 'index.html'
        links_checked += 1
        if not target.exists():
            errors.append(f'{file.relative_to(ROOT)}: missing {raw}')
            continue
        if fragment and target in pages and fragment not in pages[target].ids:
            errors.append(f'{file.relative_to(ROOT)}: missing fragment {raw}')
if errors:
    raise SystemExit('\n'.join(sorted(set(errors))))
print(f'Checked {len(pages)} pages, {links_checked} local links/assets, and {len(source_paths)} source reference paths.')
