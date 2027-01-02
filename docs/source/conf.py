#!/usr/bin/env python3

import hashlib
import json
import os
import pathlib
import re
import sys


def _project_version() -> str:
    return (pathlib.Path(__file__).resolve().parents[2] / "version.txt").read_text(
        encoding="utf-8"
    ).strip()


project = "nwchemc"
copyright = "2026-present, nwchemc developers"
author = "Rohit Goswami"
release = _project_version()
version = release

doxyrest_prefix = os.environ.get("CONDA_PREFIX")
if doxyrest_prefix:
    sys.path.insert(0, os.path.join(doxyrest_prefix, "share", "doxyrest", "sphinx"))

extensions = [
    "sphinx.ext.intersphinx",
    "sphinx_sitemap",
]
if doxyrest_prefix:
    try:
        import doxyrest  # noqa: F401
        extensions = ["doxyrest", "cpplexer"] + extensions
    except ImportError:
        pass

templates_path = ["_templates"]
exclude_patterns = [
    "_build",
    "Thumbs.db",
    ".DS_Store",
    "api/interface_nwchem_embed_c_api_nwchem_legacy_set_config.rst",
]
source_suffix = {
    ".rst": "restructuredtext",
}

intersphinx_mapping = {
    "python": ("https://docs.python.org/3", None),
}

html_theme = "shibuya"
html_static_path = ["_static"]
html_baseurl = "https://nwchemc.rgoswami.me/"
sitemap_url_scheme = "{link}"
sitemap_locales = [None]
html_extra_path = ["robots.txt", "llms.txt"]

html_theme_options = {
    "github_url": "https://github.com/OmniPotentRPC/nwchemc",
    "accent_color": "teal",
    "show_ai_links": False,
    "dark_code": True,
    "globaltoc_expand_depth": 1,
}

html_context = {
    "source_type": "github",
    "source_user": "OmniPotentRPC",
    "source_repo": "nwchemc",
    "source_version": "main",
    "source_docs_path": "/docs/orgmode/",
}

html_css_files = ["custom.css"]


def _edit_org_source(app, pagename, templatename, context, doctree):
    if pagename.startswith("api/"):
        return
    docs_path = context.get("source_docs_path", "/docs/orgmode/")
    if not docs_path.endswith("/"):
        docs_path += "/"
    org_file = pathlib.Path(__file__).resolve().parents[1] / "orgmode" / f"{pagename}.org"
    if not org_file.exists():
        return
    user = context.get("source_user", "OmniPotentRPC")
    repo = context.get("source_repo", "nwchemc")
    branch = context.get("source_version", "main")
    url = f"https://github.com/{user}/{repo}/blob/{branch}{docs_path}{pagename}.org"
    context["edit_source_url"] = url
    context["page_source_suffix"] = ".org"


def _write_full_manual(app, exception):
    if exception is not None:
        return
    docs_dir = pathlib.Path(__file__).resolve().parents[1]
    org_dir = docs_dir / "orgmode"
    chunks = []
    summary_path = pathlib.Path(__file__).resolve().parent / "llms.txt"
    if summary_path.exists():
        chunks.append(summary_path.read_text(encoding="utf-8").strip())
    for org_file in sorted(org_dir.rglob("*.org")):
        rel = org_file.relative_to(org_dir)
        chunks.append(f"\n\n---\n# {rel}\n\n{org_file.read_text(encoding='utf-8').strip()}")
    out_dir = pathlib.Path(app.outdir)
    out_file = out_dir / "llms-full.txt"
    out_file.write_text("\n".join(chunks).strip() + "\n", encoding="utf-8")

    base_url = html_baseurl.rstrip("/")
    link_header = ", ".join(
        [
            '</llms.txt>; rel="alternate"; type="text/markdown"',
            '</llms-full.txt>; rel="alternate"; type="text/markdown"',
            '</.well-known/agent-skills/index.json>; rel="service-doc"; type="application/json"',
            '</sitemap.xml>; rel="sitemap"; type="application/xml"',
        ]
    )
    (out_dir / "_headers").write_text(
        "/*\n"
        "  Strict-Transport-Security: max-age=31536000; includeSubDomains; preload\n"
        "  X-Content-Type-Options: nosniff\n"
        "  Referrer-Policy: strict-origin-when-cross-origin\n"
        "  Cross-Origin-Opener-Policy: same-origin\n"
        "  Cross-Origin-Resource-Policy: same-origin\n"
        "  Permissions-Policy: accelerometer=(), camera=(), geolocation=(), gyroscope=(), magnetometer=(), microphone=(), payment=(), usb=()\n"
        "  Content-Security-Policy: default-src 'self'; script-src 'self' 'unsafe-inline' https://antics-api.turtletech.us; style-src 'self' 'unsafe-inline'; img-src 'self' data: https:; font-src 'self' data:; connect-src 'self' https://antics-api.turtletech.us; base-uri 'self'; form-action 'self'; object-src 'none'; frame-ancestors 'none'\n"
        "  Content-Signal: ai-train=yes, search=yes, ai-input=yes\n"
        "  No-Vary-Search: params\n"
        "  Vary: Accept\n"
        f"  Link: {link_header}\n\n"
        "/llms.txt\n"
        "  Content-Type: text/markdown; charset=utf-8\n"
        "  Access-Control-Allow-Origin: *\n"
        "  Cross-Origin-Resource-Policy: cross-origin\n"
        "  Cache-Control: public, max-age=3600\n\n"
        "/llms-full.txt\n"
        "  Content-Type: text/markdown; charset=utf-8\n"
        "  Access-Control-Allow-Origin: *\n"
        "  Cross-Origin-Resource-Policy: cross-origin\n"
        "  Cache-Control: public, max-age=3600\n\n"
        "/.well-known/agent-skills/index.json\n"
        "  Content-Type: application/json; charset=utf-8\n"
        "  Access-Control-Allow-Origin: *\n"
        "  Cross-Origin-Resource-Policy: cross-origin\n"
        "  Cache-Control: public, max-age=3600\n\n"
        "/.well-known/agent-skills/nwchemc/SKILL.md\n"
        "  Content-Type: text/markdown; charset=utf-8\n"
        "  Access-Control-Allow-Origin: *\n"
        "  Cross-Origin-Resource-Policy: cross-origin\n"
        "  Cache-Control: public, max-age=3600\n\n"
        "/.well-known/security.txt\n"
        "  Content-Type: text/plain; charset=utf-8\n"
        "  Access-Control-Allow-Origin: *\n"
        "  Cross-Origin-Resource-Policy: cross-origin\n"
        "  Cache-Control: public, max-age=3600\n",
        encoding="utf-8",
    )
    (out_dir / "_routes.json").write_text(
        json.dumps(
            {
                "version": 1,
                "include": ["/", "/index.html", "/.well-known/*"],
                "exclude": [
                    "/.well-known/security.txt",
                    "/.well-known/api-catalog",
                    "/.well-known/agent-skills/*",
                ],
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    skill_slug = "nwchemc"
    skill_desc = (
        "Look up nwchemc C and Fortran embedding APIs, Cap'n Proto request schemas, "
        "and energy/gradient workflows for rgpot and eOn."
    )
    skill_md = "\n".join(
        [
            "---",
            f"name: {skill_slug}",
            f"description: {skill_desc}",
            "version: 1.0.0",
            "---",
            "",
            "# nwchemc Guide",
            "",
            "Use this skill when calling NWChem from C or Fortran through nwchemc and Cap'n Proto schemas.",
            "",
            "## Discovery endpoints",
            "",
            f"- Concise guide: `{base_url}/llms.txt`",
            f"- Full manual: `{base_url}/llms-full.txt`",
            f"- Security contact (RFC 9116): `{base_url}/.well-known/security.txt`",
            f"- XML sitemap: `{base_url}/sitemap.xml`",
            "",
            "## Content negotiation",
            "",
            f"Request public pages on `{base_url}/` with `Accept: text/markdown` to receive Markdown with `x-markdown-tokens`, `Vary: Accept`, `Content-Signal`, and RFC 8288 `Link` headers.",
            "",
        ]
    )
    skills_dir = out_dir / ".well-known" / "agent-skills"
    skill_dir = skills_dir / skill_slug
    skill_dir.mkdir(parents=True, exist_ok=True)
    skill_path = skill_dir / "SKILL.md"
    skill_path.write_text(skill_md, encoding="utf-8")
    digest = hashlib.sha256(skill_path.read_bytes()).hexdigest()
    (skills_dir / "index.json").write_text(
        json.dumps(
            {
                "$schema": "https://schemas.agentskills.io/discovery/0.2.0/schema.json",
                "skills": [
                    {
                        "name": skill_slug,
                        "type": "skill-md",
                        "description": skill_desc,
                        "url": f"{base_url}/.well-known/agent-skills/{skill_slug}/SKILL.md",
                        "digest": f"sha256:{digest}",
                    }
                ],
            },
            ensure_ascii=False,
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )
    (out_dir / ".well-known" / "security.txt").write_text(
        "-----BEGIN PGP SIGNED MESSAGE-----\n"
        "Hash: SHA512\n"
        "\n"
        "Contact: mailto:rgoswami@ieee.org\n"
        "Expires: 2027-12-31T23:59:59Z\n"
        "Encryption: openpgp4fpr:74b1f67d8e43a94a755407689ccce36402cb49a6\n"
        "Preferred-Languages: en\n"
        "Canonical: https://nwchemc.rgoswami.me/.well-known/security.txt\n"
        "\n"
        "-----BEGIN PGP SIGNATURE-----\n"
        "\n"
        "iHUEARYKAB0WIQTLWnIjE7Jxfx+YNxaG0nKo6W94UwUCazcYogAKCRCG0nKo6W94\n"
        "U3UTAQCCaHX6M5HnM7uNIvqZF2ki0ymA0WQjksJx8OIRXy+h5AEA13R8DrZT1ss5\n"
        "BsaWVAMLZSEhlA1nML3sFxGlpEiG1Ac=\n"
        "=GKXx\n"
        "-----END PGP SIGNATURE-----\n",
        encoding="utf-8",
    )


def _manual_preview(app, pagename, templatename, context, doctree):
    """Give generated reference pages and the manual a shared preview."""
    import html
    import re

    from docutils import nodes

    meta = dict(context.get("meta") or {})
    if not meta.get("cover") and not meta.get("image"):
        meta["cover"] = html_baseurl + "_static/preview.png"
    if pagename == "index":
        meta["description"] = "Call NWChem from C and Fortran, choose the calculation with Cap'n Proto and retrieve energies and gradients for use in rgpot and eOn."
    elif not meta.get("description"):
        title = context.get("title") or pagename.rsplit("/", 1)[-1]
        title = html.unescape(re.sub("<[^>]*>", "", title))
        meta["description"] = f"{title} in the {project} manual."
        if doctree is not None:
            for para in doctree.findall(nodes.paragraph):
                text = " ".join(para.astext().split())
                if len(text) >= 45:
                    if len(text) > 160:
                        text = text[:157].rsplit(" ", 1)[0] + "..."
                    meta["description"] = text
                    break
    context["meta"] = meta


def _drop_api_index_files(app, pagename, templatename, context, doctree):
    """Leave out the script and the colours that the API index brings along.

    The script needs jQuery, which no page loads, and stops with an error. The
    colours are made for a light page: on the dark code blocks of this theme
    names are black. ``custom.css`` marks the entry of an address, and the
    theme colours the code.
    """
    for kind, name in (
        ("script_files", "target-highlight.js"),
        ("css_files", "doxyrest-pygments.css"),
    ):
        context[kind] = [
            entry
            for entry in context.get(kind, [])
            if name not in str(getattr(entry, "filename", entry))
        ]


def _drop_foreign_fonts(app, exception):
    """Take the font rules that name another host out of the style sheets.

    The policy of this site allows its own fonts alone. A browser reports a
    refused font rule on every page, also for a font that no text uses.
    """
    if exception is not None or app.builder.format != "html":
        return
    foreign = re.compile(r"@font-face\s*\{[^{}]*url\(\s*[\"']?https?://[^{}]*\}")
    for sheet in (pathlib.Path(app.outdir) / "_static").rglob("*.css"):
        styles = sheet.read_text(encoding="utf-8")
        own = foreign.sub("", styles)
        if own != styles:
            sheet.write_text(own, encoding="utf-8")


def setup(app):
    app.connect("html-page-context", _manual_preview, priority=620)
    app.connect("html-page-context", _edit_org_source)
    app.connect("html-page-context", _drop_api_index_files)
    app.connect("build-finished", _write_full_manual)
    app.connect("build-finished", _drop_foreign_fonts)
