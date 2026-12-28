# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Pete Walton
"""The web server's looking for words: that each place is asked in its own way, and that the next is tried when one won't do."""
import asyncio, http.server, json, os, sys, threading, urllib.parse
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'server'))
sys.dont_write_bytecode = True
import pocketweb, search

WORDS = 'caf\u00e9 & tea'
wrong, asked = {}, []
SAYS = {'brave': {'web': {'results': [{'title': 'One <strong>two</strong>', 'url': 'https://one.example/', 'description': 'Tom &amp; <b>Jerry</b>'}, {'title': 'bad', 'url': 'javascript:1'}]}},
        'marginalia': {'results': [{'url': 'https://m.example/', 'title': 'M', 'description': 'small'}]},
        'wikipedia': {'pages': [{'key': 'Psion_Series_5', 'title': 'Psion Series 5', 'excerpt': 'the <span class="x">Psion</span>', 'description': 'A computer'}]},
        'wiby': [{'URL': 'http://w.example/', 'Title': 'Techno&#39;s Page', 'Snippet': ' old  words ', 'Description': ''}],
        'open': {'success': True, 'data': {'web': [{'title': 'Tea shop', 'url': 'https://shop.example/', 'description': 'a'}, {'title': 'Tea fans', 'url': 'https://fans.example', 'description': 'tea'}, {'title': 'Series 5 tea', 'url': 'https://www.en.wikipedia.org/wiki/Psion_Series_5/', 'description': 'b'}]}},
        'search': {'results': [{'url': 'https://s.example/', 'title': 'S', 'content': 'many'}], 'unresponsive_engines': []}}


class There(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        q = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        need(q == {'query': WORDS, 'limit': 10, 'country': 'GB'}, 'how it asks')
        asked.append('open')
        self.send_response(wrong.get('open', 200))
        self.end_headers()
        self.wfile.write(json.dumps(SAYS['open']).encode())

    def do_GET(self):
        u = urllib.parse.urlsplit(self.path)
        what = u.path.strip('/')
        asked.append(what)
        need(urllib.parse.parse_qs(u.query)['q'][0] in (WORDS, 'psion') and self.headers['User-Agent'].startswith('PsirenLink'), 'how it asks')
        self.send_response(wrong.get(what, 200))
        self.end_headers()
        self.wfile.write(json.dumps(SAYS[what]).encode())

    def log_message(self, *a):
        pass


def need(ok, what):
    if not ok:
        print('wrong:', what)
        os._exit(1)


async def main():
    h = http.server.ThreadingHTTPServer(('127.0.0.1', 0), There)
    threading.Thread(target=h.serve_forever, daemon=True).start()
    at = f'http://127.0.0.1:{h.server_port}'
    for k in search.ASKS:
        search.ASKS[k] = f'{at}/{k}?q='
    s = {'search': 'frog', 'brave': '', 'marginalia': '', 'searxng': '', 'off': ['open', 'duck'], 'engines': [], 'afresh': True}
    f = search.Finder(s)
    page, duck = [None, "isn't answering"], [None, 'takes this for a robot']

    async def look(with_='', *has):
        asked.clear()

        async def look_at(url, frog):
            if frog == 'duck':
                need(url == 'https://html.duckduckgo.com/html/?q=caf%C3%A9+%26+tea&kl=uk-en', 'how DuckDuckGo is asked')
                asked.append('duck')
                return duck
            asked.append('page')
            return page
        g = await f.find(with_, WORDS, look_at, lambda t: None)
        pocketweb.pack(g, 0, 1)
        all_ = g['body'] + '\n' + '\n'.join(g['links'])
        for x in has:
            need(x in all_, f'{x!r} in {all_!r}')
        return asked
    await look('', "FrogFind isn't answering", 'From Wikipedia', '/wiki/Psion_Series_5', 'A computer. the Psion', 'From Wiby', "Techno's Page", 'old words', 'pocketfind:frog:caf%C3%A9+%26+tea')
    need('page' not in await look('', "FrogFind isn't answering"), 'leaving one alone for a while')
    s.update(brave='k', marginalia='k', searxng=at, search='searxng')
    need(await look('', 'From SearXNG', 'many', 'pocketfind:brave:') == ['search'], 'its own SearXNG first')
    wrong['search'] = 403
    need(await look('', 'json has to be', 'From Brave Search', 'One two', 'Tom & Jerry') == ['search', 'brave'], 'then Brave')
    wrong['brave'] = 429
    await look('', 'Brave Search has had enough searches', 'From Marginalia')
    wrong.update(marginalia=500, wiby=500, wikipedia=500)
    await look('', "Wikipedia isn't answering", 'Nothing was found')
    wrong.clear()
    await look('', 'From SearXNG')               # they were all resting, so they're tried again
    s['search'] = 'wiby'
    f.changed()
    need(await look('', 'From Wiby') == ['wiby'], 'the one that was chosen')
    s['search'] = 'https://own.example/?q=%s'
    page[:] = [{'title': 'x', 'url': 'https://own.example/?q=x', 'links': ['https://a.example/'], 'fields': [], 'pics': [], 'body': '\x01pHere'}, '']
    need(await look('', 'Here', 'pocketfind:searxng:') == ['page'], 'somewhere of their own')
    s['search'] = 'brave'
    # What's been found is kept, and what's been turned off isn't asked.
    s.update(afresh=False, off=['searxng', 'open', 'duck'])
    f.changed()
    await look('', 'From Brave')
    need(not await look('', 'From Brave', 'Found at ', 'pocketfind:!:'), "it's remembered")
    need(await look('!', 'From Brave') == ['brave'], 'asking again')
    (key, (t, g)), = f.kept.items()
    f.kept[key] = (t - 2 * 86400, g)
    wrong.update(brave=500, marginalia=500, wiby=500, wikipedia=500)
    page[:] = [None, "isn't answering"]
    await look('', "Nothing's answering, so this was found on ", 'From Brave')
    s['off'] = list(search.ENGINES)
    need(await f.find('', 'x', None, None) is None, "they're all off")
    wrong.clear()
    s.update(afresh=True, off=['open', 'duck'], search='searxng')
    f.changed()
    need(await f.find('nothing', 'x', None, None) is None, "a place that there isn't")
    SAYS['search'] = {'results': [], 'unresponsive_engines': [['a', 'b']]}
    await look('', "can't get an answer out of any", 'From Brave')
    # Our own: DuckDuckGo first. If it says no it's left alone, for longer than most.
    s.update(search='', off=[], searxng='', brave='', marginalia='')
    f.changed()
    duck[:] = [[('Tea by the duck', 'https://duck.example/', 'x')], '']
    need(sorted(await look('', 'Tea by the duck', 'From DuckDuckGo, Wikipedia and Wiby.')) == ['duck', 'wiby', 'wikipedia'], 'DuckDuckGo and the small ones')
    duck[:] = [None, 'takes this for a robot']
    got = await look('', 'Tea shop', 'From Firecrawl')
    need('duck' in got and 'open' in got and f.rests['duck'][0] - f.rests.get('x', (0,))[0] > 5 * 3600, 'the next one')
    need('duck' not in await look(''), 'leaving it alone')
    all_ = search.ducks([[' <b>One</b> ', 'https://a.example/', None], ['Two', '', 'x'], ['', 'https://b.example/', '']])
    need(all_ == [('One', 'https://a.example/', '')], "what's on its page")
    # Without it: one list, the same page once, and with two that know the whole web, they take turns.
    s.update(search='', off=['duck'], searxng='', brave='', marginalia='')
    f.changed()
    got = await look('', '1' + WORDS + '\n\x01p\x02000Series 5 tea\x03', 'Tea shop\x03 \u2013 shop.example. a', 'From Firecrawl, Wikipedia and Wiby.')
    need(sorted(got) == ['open', 'wiby', 'wikipedia'], 'asking together')
    s['brave'] = 'k'
    all_ = [x for _ in range(4) for x in await look('')]
    need(all_.count('open') == all_.count('brave') == 2, 'taking turns')
    wrong['open'] = 429
    all_ = [x for _ in range(4) for x in await look('', 'One two')]
    need(all_.count('open') == 1 and all_.count('brave') == 4, 'the other one doing it')
    s['brave'] = ''
    await look('', 'Firecrawl has had enough searches for today', 'From Wikipedia and Wiby.')
    wrong.update(wiby=500, wikipedia=500)
    await look('', "Wiby isn't answering", 'Nothing was found.')
    wrong.clear()
    need(search.try_searxng(at[7:] + '/search') == at, 'finding a SearXNG')
    wrong['brave'] = 401
    try:
        search.ask(s, 'brave', 'psion')
        need(False, 'a bad key')
    except search.BadKey:
        pass
    need(search.words_in(search.for_words('wiby', WORDS)) == ('wiby', WORDS) and search.words_in('https://a.example/') is None, 'its addresses')
    r = lambda x, *w: {'title': x, 'url': 'https://a.example/', 'content': None, 'engines': list(w)}
    l = [r('Psion 5mx models', 'ddg'), r('Cheap Flights to Islamabad', 'bing'), r('Psion Series 5', 'ddg', 'bing'), r('Flights from Liverpool', 'bing'), r('Last-minute flights', 'bing'), r('A British palmtop', 'ddg'), r('series5mx', 'bing')]
    left, bad = search.nonsense('the Psion 5mx', l)
    need(bad == {'bing': 3, 'ddg': 1} and [l.index(x) for x in left] == [0, 2, 6], 'leaving out nonsense')
    need(search.nonsense('psion', l[:3])[0] == l[:3], 'too few to tell')
    need(search.nonsense('psoin', l) == (l, {}) and search.nonsense('how to', l) == (l, {}), "when it's only spelt wrong")
    print('right')
asyncio.run(main())
