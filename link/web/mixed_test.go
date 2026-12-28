// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
package web

import (
	"context"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"sync"
	"testing"
	"time"
)

func TestTogether(t *testing.T) {
	var mu sync.Mutex
	asked, wrong := map[string]int{}, map[string]int{}
	h := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		with := strings.Trim(r.URL.Path, "/")
		mu.Lock()
		asked[with]++
		c := wrong[with]
		mu.Unlock()
		if c == 1 {
			time.Sleep(3 * time.Second)
		} else if c != 0 {
			w.WriteHeader(c)
			return
		}
		io.WriteString(w, map[string]string{
			"open":      `{"success":true,"data":{"web":[{"title":"Psion shop","url":"https://shop.example/","description":"a"},{"title":"Psion Series 5","url":"https://www.en.wikipedia.org/wiki/Psion_Series_5/","description":"b"},{"title":"Psion fans","url":"https://fans.example/","description":"c"},{"title":"Psion parts","url":"https://parts.example/","description":"c"}]}}`,
			"brave":     `{"web":{"results":[{"title":"Psion by Brave","url":"https://b.example/"}]}}`,
			"wikipedia": `{"pages":[{"key":"Psion_Series_5","title":"Psion Series 5","excerpt":"a palmtop computer"},{"key":"Fish","title":"Fish","excerpt":"swims"}]}`,
			"wiby":      `[{"URL":"http://old.example/","Title":"My Psion page","Snippet":"old"}]`,
		}[with])
	}))
	defer h.Close()
	was := asksAt
	defer func() { asksAt = was }()
	asksAt = map[string]string{}
	for e := range was {
		asksAt[e] = h.URL + "/" + e + "?q="
	}
	set := Usual()
	set.Afresh = true
	s := &Server{Settings: func() Settings { return set }, rests: map[string]rest{}, looks: map[string]Look{}, inside: map[string]string{}, kept: map[string]kept{}}
	look := func() string {
		t.Helper()
		g, err := s.find(context.Background(), &Tab{surface: noBrowser{}}, "", "psion", false, func(string) {})
		if err != nil {
			t.Fatal(err)
		}
		if b, _ := Pack(g, 0, 1); len(b) == 0 {
			t.Error("it won't pack")
		}
		return g.Body + "\n" + strings.Join(g.Links, "\n")
	}
	inThatOrder := func(got string, l ...string) {
		t.Helper()
		at := 0
		for _, x := range l {
			i := strings.Index(got[at:], x)
			if i < 0 {
				t.Fatalf("there's no %q next in %q", x, got)
			}
			at += i + len(x)
		}
	}
	// Two of them have the second one, so it's first, and it's only there once. The fish isn't about it.
	g := look()
	inThatOrder(g, "Psion Series 5\x03 \u2013 en.wikipedia.org. a palmtop", "Psion shop", "Psion fans", "Psion parts", "My Psion page", "From Firecrawl, Wikipedia and Wiby.")
	if strings.Contains(g, "Fish") || strings.Count(g, "Psion Series 5") != 1 {
		t.Error(g)
	}
	// They take turns, when there are two that know the whole web.
	set.Brave = "k"
	clear(asked)
	for range 4 {
		look()
	}
	if asked["open"] != 2 || asked["brave"] != 2 || asked["wiby"] != 4 {
		t.Error(asked)
	}
	// One that's had enough is left alone, and the other does it, with nothing said.
	mu.Lock()
	wrong["open"] = 429
	clear(asked)
	mu.Unlock()
	for range 4 {
		if g = look(); !strings.Contains(g, "Psion by Brave") || strings.Contains(g, "enough") {
			t.Error(g)
		}
	}
	if asked["open"] != 1 || asked["brave"] != 4 {
		t.Error(asked)
	}
	// Without either, there's what the small ones have, and why.
	set.Brave = ""
	inThatOrder(look(), "Firecrawl has had enough searches for today", "Pages can't be opened here", "Psion Series 5", "From Wikipedia and Wiby.")
	mu.Lock()
	wrong["wikipedia"], wrong["wiby"] = 500, 500
	mu.Unlock()
	inThatOrder(look(), "Wiby isn't answering", "Nothing was found.")
	// A slow one isn't waited for.
	mu.Lock()
	clear(wrong)
	wrong["wiby"] = 1
	mu.Unlock()
	s.Changed()
	began := time.Now()
	if g = look(); time.Since(began) > 2500*time.Millisecond || strings.Contains(g, "Wiby and") || !strings.Contains(g, "Psion shop") {
		t.Error(time.Since(began), g)
	}
	// What was found is kept, even when nothing answers later.
	set.Afresh = false
	look()
	mu.Lock()
	clear(asked)
	mu.Unlock()
	if inThatOrder(look(), "Psion shop", "Found at "); len(asked) != 0 {
		t.Error(asked)
	}
	k := s.kept["\npsion"]
	k.when = time.Now().Add(-48 * time.Hour)
	s.kept["\npsion"] = k
	mu.Lock()
	for _, e := range inOrder {
		wrong[e] = 500
	}
	mu.Unlock()
	inThatOrder(look(), "Psion shop", "Nothing's answering, so this was found on ")
}
