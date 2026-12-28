// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
package main

import (
	"bytes"
	"embed"
	"encoding/json"
	"errors"
	"io"
	"mime"
	"net/http"
	"os"
	"path"
	"path/filepath"
	"regexp"
	"strings"

	"kilobyte.uk/psirenlink/psion"
)

// Psiren Studio is the website's, put in here by packaging/studio.sh. Without it there's only a note there, and no way to Studio.
//
//go:embed all:studio
var studioFiles embed.FS

// Its compiler and its Psion are WebAssembly, it puts things where they go with styles, and the Psion's in a frame.
const studioPolicy = "default-src 'self'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self' 'unsafe-inline'; frame-ancestors 'self'"

func studioHere() bool { _, err := studioFiles.Open("studio/studio.html"); return err == nil }

var projectName = regexp.MustCompile(`^\w{1,40}$`)

const biggestProject = 8 << 20

// studio is what Studio needs, besides what the rest of the window does: itself, somewhere to keep what's made with it (as each time
// this starts it's at a new address, which is another website to the browser), and somewhere for files that are saved.
func (p *Page) studio(m *http.ServeMux) {
	m.HandleFunc("GET /studio/{file...}", func(w http.ResponseWriter, r *http.Request) {
		f := r.PathValue("file")
		b, err := studioFiles.ReadFile("studio/" + f)
		if err != nil {
			http.NotFound(w, r)
			return
		}
		t := mime.TypeByExtension(path.Ext(f))
		if known := map[string]string{".html": "text/html; charset=utf-8", ".css": "text/css", ".js": "text/javascript", ".svg": "image/svg+xml", ".wasm": "application/wasm", ".woff2": "font/woff2", ".bin": "application/octet-stream"}[path.Ext(f)]; known != "" {
			t = known
		}
		if path.Ext(f) == ".html" {
			b = bytes.Replace(b, []byte("<html "), []byte("<html data-link "), 1)
		}
		w.Header().Set("Content-Type", t)
		w.Write(b)
	})
	folder := filepath.Join(p.folder, "Studio")
	file := func(name string) string { return filepath.Join(folder, "app "+name+".json") }
	m.HandleFunc("GET /api/projects", func(w http.ResponseWriter, r *http.Request) {
		all := map[string]json.RawMessage{}
		l, _ := os.ReadDir(folder)
		for _, e := range l {
			name, ok := strings.CutPrefix(strings.TrimSuffix(e.Name(), ".json"), "app ")
			if b, err := os.ReadFile(filepath.Join(folder, e.Name())); ok && err == nil && strings.HasSuffix(e.Name(), ".json") && projectName.MatchString(name) && json.Valid(b) {
				all[name] = b
			}
		}
		give(w, all, nil)
	})
	m.HandleFunc("PUT /api/project", func(w http.ResponseWriter, r *http.Request) {
		name := r.URL.Query().Get("name")
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, biggestProject))
		if err == nil && (!projectName.MatchString(name) || !json.Valid(b)) {
			err = errors.New("That can't be kept")
		}
		if err == nil {
			err = os.MkdirAll(folder, 0o700)
		}
		if err == nil {
			if err = os.WriteFile(file(name)+".part", b, 0o600); err == nil {
				err = os.Rename(file(name)+".part", file(name))
			}
		}
		give(w, true, err)
	})
	m.HandleFunc("POST /api/projectdel", func(w http.ResponseWriter, r *http.Request) {
		if a, ok := asked(w, r); ok {
			var err error
			if projectName.MatchString(a.Name) {
				err = os.Remove(file(a.Name))
			}
			give(w, true, err)
		}
	})
	// Something that's been made, to go where files from the Psion do.
	m.HandleFunc("PUT /api/keepfile", func(w http.ResponseWriter, r *http.Request) {
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, biggestProject))
		if err == nil {
			err = os.MkdirAll(p.saves, 0o755)
		}
		to := free(filepath.Join(p.saves, psion.Name(path.Base(r.URL.Query().Get("name")))))
		if err == nil {
			err = os.WriteFile(to, b, 0o644)
		}
		give(w, filepath.Base(to), err)
	})
}
