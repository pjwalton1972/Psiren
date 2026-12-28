// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
package web

import (
	"errors"
	"net/url"
	"strings"
	"time"
)

// DuckDuckGo is asked first. It has no way in for programs, so its plain page is opened as the person would open it, in the same
// browser that opens everything else for them, saying what it is. If it says no, it's left alone for a good while.

var (
	duckAt   = "https://html.duckduckgo.com/html/"
	regions  = map[string]string{"GB": "uk-en", "IE": "ie-en", "US": "us-en", "CA": "ca-en", "AU": "au-en", "NZ": "nz-en"}
	errRobot = errors.New("takes this for a robot")
)

const (
	robotRests = 6 * time.Hour
	mostDuck   = 15
	// What's on that page. The advertisements lead through its own address, and stay behind.
	duckScript = `[...document.querySelectorAll('a.result__a')].filter(a => !a.closest('.result--ad')).map(a => {
            let to = a.href;
            try { const u = new URL(to); if (/(^|\.)duckduckgo\.com$/.test(u.hostname)) to = u.pathname === '/l/' && u.searchParams.get('uddg') || ''; } catch { to = ''; }
            const s = a.closest('.result') && a.closest('.result').querySelector('.result__snippet');
            return [a.innerText, to, s ? s.innerText : ''];
        })`
)

func (t *Tab) duck(words, country string) ([]result, error) {
	if err := t.open(); err != nil {
		return nil, errors.New("needs a browser, and there isn't one here")
	}
	to := duckAt + "?q=" + url.QueryEscape(words)
	if r := regions[country]; r != "" {
		to += "&kl=" + r
	}
	if t.visit(to, false) != nil || t.read(false) != nil { // it's read as any page is, so that nobody fills in the last one's boxes on it
		return nil, errors.New("isn't answering")
	}
	if robots(t.got) != nil {
		return nil, errRobot
	}
	var all [][]string
	if t.script(duckScript, false, &all) != nil {
		return nil, errors.New("said something strange")
	}
	var l []result
	for _, r := range all {
		if len(r) != 3 || len(l) == mostDuck {
			continue
		}
		if title := tidy(r[0], 120); title != "" && http_.MatchString(r[1]) {
			l = append(l, result{title, r[1], tidy(r[2], 200)})
		}
	}
	if len(l) == 0 && !strings.Contains(strings.ToLower(t.got.Body), "no results") {
		return nil, errors.New("said something strange")
	}
	return l, nil
}
