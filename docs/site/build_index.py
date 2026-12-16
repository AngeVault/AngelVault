#!/usr/bin/env python3
# régénère assets/search-index.js depuis les titres des pages, à relancer après une modification
import html
import json
import re
import unicodedata
from html.parser import HTMLParser
from pathlib import Path

SITE = Path(__file__).resolve().parent


def slug(text):
    text = unicodedata.normalize("NFD", text.lower())
    text = "".join(c for c in text if not unicodedata.combining(c))
    return re.sub(r"[^a-z0-9]+", "-", text).strip("-")


class Sections(HTMLParser):
    def __init__(self):
        super().__init__()
        self.sections = []
        self.title = ""
        self.heading = None
        self.skip = 0

    def handle_starttag(self, tag, attrs):
        if tag in ("script", "style", "footer"):
            self.skip += 1
        elif tag in ("h1", "h2", "h3"):
            self.heading = {"level": tag, "id": dict(attrs).get("id"), "title": "", "text": ""}

    def handle_endtag(self, tag):
        if tag in ("script", "style", "footer"):
            self.skip -= 1
        elif tag in ("h1", "h2", "h3") and self.heading:
            h = self.heading
            h["title"] = " ".join(h["title"].split())
            h["id"] = h["id"] or slug(h["title"])
            if tag == "h1":
                self.title = h["title"]
            self.sections.append(h)
            self.heading = None

    def handle_data(self, data):
        if self.skip:
            return
        if self.heading:
            self.heading["title"] += data
        elif self.sections:
            self.sections[-1]["text"] += data


def main():
    index = []
    for page in sorted(SITE.glob("*.html")):
        parser = Sections()
        parser.feed(page.read_text(encoding="utf-8"))
        for s in parser.sections:
            url = page.name if s["level"] == "h1" else f"{page.name}#{s['id']}"
            text = " ".join(html.unescape(s["text"]).split())[:1500]
            index.append({"title": s["title"], "page": parser.title, "url": url, "text": text})
    out = SITE / "assets" / "search-index.js"
    out.write_text("window.SEARCH_INDEX = " + json.dumps(index, ensure_ascii=False) + ";\n", encoding="utf-8")
    print(f"{len(index)} sections -> {out.relative_to(SITE)}")


if __name__ == "__main__":
    main()
