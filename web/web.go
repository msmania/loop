// Package web holds the page that shows fields.
package web

import "embed"

//go:embed index.html app.js editor.js style.css
var Files embed.FS
