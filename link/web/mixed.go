// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
package web

import (
	"context"
	"net/url"
	"slices"
	"sort"
	"strings"
	"time"
)

// Our own search. DuckDuckGo's asked first. If it doesn't answer, one of the others that know the whole web is, and they take turns,
// so that none of them gets more than its share; and FrogFind only when there's nowhere else. The ones that know a little are asked
// at the same time. What they've all found goes in one list, with what's near the top for several of them at the top.
// server/search.py has the same.

var (
	wide   = []string{"open", "brave", "searxng"}
	small  = []string{"marginalia", "wikipedia", "wiby"}
	worthy = map[string]float64{"marginalia": 0.7, "wikipedia": 0.75, "wiby": 0.4}
	few    = map[string]int{"marginalia": 5, "wikipedia": 3, "wiby": 3} // when there's something from the whole web too
)

const (
	smallWait = 1500 * time.Millisecond // for the small ones, once there's something from the whole web
	mostFound = 20
)

func (s *Server) together(ctx context.Context, t *Tab, set Settings, words string, whole bool, say func(string)) (*Got, bool, error) {
	l := set.order()
	if len(l) == 0 {
		return nil, false, Trouble("Every place to look has been turned off, in the computer's settings")
	}
	tired := s.resting(l)
	var why []string
	awake := func(from []string) (o []string) {
		for _, e := range from {
			if !slices.Contains(l, e) {
				continue
			}
			if w, ok := tired[e]; ok {
				why = append(why, engines[e]+" "+w)
			} else {
				o = append(o, e)
			}
		}
		return o
	}
	say("Searching")
	ctx, stop := context.WithTimeout(ctx, 90*time.Second)
	defer stop()
	type answer struct {
		found
		err error
	}
	asked, answers := awake(small), make(chan answer, len(small))
	for _, e := range asked {
		go func() {
			began := time.Now()
			r, _, err := set.ask(ctx, e, words)
			if err == nil {
				s.went(e, len(r), "", began)
			} else if ctx.Err() == nil {
				s.went(e, 0, err.Error(), began)
			}
			answers <- answer{found{e, r}, err}
		}()
	}

	var all []found
	if len(awake([]string{"duck"})) > 0 {
		began := time.Now()
		if r, err := t.duck(words, set.Country); err != nil {
			why = append(why, "DuckDuckGo "+err.Error())
			s.went("duck", 0, err.Error(), began)
		} else if s.went("duck", len(r), "", began); len(r) > 0 {
			all = append(all, found{"duck", r})
		} else {
			why = append(why, "DuckDuckGo found nothing")
		}
	}
	big := awake(wide)
	if len(all) > 0 {
		big = nil
	}
	if n := len(big); n > 1 {
		s.mu.Lock()
		k := s.turn % n
		s.turn++
		s.mu.Unlock()
		big = append(append([]string{}, big[k:]...), big[:k]...)
	}
	for _, e := range big {
		began := time.Now()
		r, in, err := set.ask(ctx, e, words)
		if s.insides(in); ctx.Err() != nil {
			break
		}
		if err != nil {
			why = append(why, engines[e]+" "+err.Error())
			s.went(e, 0, err.Error(), began)
			continue
		}
		if s.went(e, len(r), "", began); len(r) > 0 {
			all = append(all, found{e, r})
			break
		}
		why = append(why, engines[e]+" found nothing")
	}
	if len(all) == 0 && ctx.Err() == nil && len(awake([]string{"frog"})) > 0 {
		say("Looking with FrogFind")
		began := time.Now()
		g, w, err := t.lookAt(strings.ReplaceAll(frogAt, "%s", url.QueryEscape(words)), true, whole)
		switch {
		case err != nil:
			why = append(why, "Pages can't be opened here")
		case w == "":
			s.went("frog", len(g.Links), "", began)
			return set.elsewhere(g, words, "frog"), len(why) == 0, nil
		default:
			why = append(why, "FrogFind "+w)
			s.went("frog", 0, w, began)
		}
	}
	wait := 10 * time.Second
	if len(all) > 0 {
		wait = smallWait
	}
	late, sure := time.After(wait), len(all) > 0
waiting:
	for range asked {
		select {
		case a := <-answers:
			if a.err != nil {
				why = append(why, engines[a.with]+" "+a.err.Error())
			} else {
				all = append(all, a.found)
			}
		case <-late:
			break waiting
		case <-ctx.Done():
			break waiting
		}
	}
	sort.Slice(all, func(i, j int) bool { return slices.Index(inOrder, all[i].with) < slices.Index(inOrder, all[j].with) })
	if sure {
		why = nil // there's plenty without them
	}
	return set.elsewhere(mixed(words, all, why, sure), words), sure, nil
}

// samePage is an address without what doesn't matter, to tell when two have found the same.
func samePage(to string) string {
	u, err := url.Parse(to)
	if err != nil {
		return to
	}
	o := strings.TrimPrefix(strings.ToLower(u.Host), "www.") + strings.TrimSuffix(u.EscapedPath(), "/")
	if u.RawQuery != "" {
		o += "?" + u.RawQuery
	}
	return o
}

// blend makes one list of what they've all found, the best first.
func blend(words string, all []found, sure bool) []result {
	type one struct {
		result
		by    []string
		score float64
	}
	var l []*one
	have := map[string]*one{}
	for _, f := range all {
		weight := worthy[f.with]
		if weight == 0 {
			weight = 1
		}
		for i, r := range f.l {
			if sure && few[f.with] > 0 && i >= few[f.with] {
				break
			}
			k := samePage(r.to)
			x := have[k]
			if x == nil {
				x = &one{result: r}
				have[k] = x
				l = append(l, x)
			} else if len(r.about) > len(x.about) {
				x.about = r.about
			}
			if !slices.Contains(x.by, f.with) {
				x.by = append(x.by, f.with)
				x.score += weight / float64(8+i)
			}
		}
	}
	text := make([]from, len(l))
	for i, x := range l {
		text[i] = from{x.by, x.title + " " + x.to + " " + x.about}
	}
	beside, _ := nonsense(words, text)
	var good []*one
	for i, x := range l {
		if !beside[i] {
			good = append(good, x)
		}
	}
	sort.SliceStable(good, func(i, j int) bool { return good[i].score > good[j].score })
	var o []result
	for _, x := range good[:min(len(good), mostFound)] {
		o = append(o, x.result)
	}
	return o
}

// mixed is a page of ours with that.
func mixed(words string, all []found, why []string, sure bool) *Got {
	g := &Got{Title: words, URL: forWords("", words)}
	b := "\x011" + tidy(words, 100)
	if len(why) > 0 {
		b += "\n\x01p" + strings.Join(why, ". ") + "."
	}
	for _, r := range blend(words, all, sure) {
		b += "\n\x01p\x02" + Mark(len(g.Links)) + r.title + "\x03 \u2013 " + strings.TrimPrefix(hostOf(r.to), "www.")
		if r.about != "" {
			b += ". " + r.about
		}
		g.Links = append(g.Links, r.to)
	}
	if len(g.Links) == 0 {
		g.Body = b + none
		return g
	}
	var who []string
	for _, f := range all {
		if len(f.l) > 0 {
			who = append(who, engines[f.with])
		}
	}
	names := who[0]
	if n := len(who); n > 1 {
		names = strings.Join(who[:n-1], ", ") + " and " + who[n-1]
	}
	g.Body = b + "\n\x01pFrom " + names + "."
	return g
}
