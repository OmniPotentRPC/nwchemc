#!/usr/bin/env python3

import os
import pathlib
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
html_extra_path = ["robots.txt", "llms.txt"]

html_theme_options = {
    "github_url": "https://github.com/OmniPotentRPC/nwchemc",
    "accent_color": "teal",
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


def _write_llms_full(app, exception):
    if exception is not None:
        return
    docs_dir = pathlib.Path(__file__).resolve().parents[1]
    org_dir = docs_dir / "orgmode"
    chunks = []
    llms_txt = pathlib.Path(__file__).resolve().parent / "llms.txt"
    if llms_txt.exists():
        chunks.append(llms_txt.read_text(encoding="utf-8").strip())
    for org_file in sorted(org_dir.rglob("*.org")):
        rel = org_file.relative_to(org_dir)
        chunks.append(f"\n\n---\n# {rel}\n\n{org_file.read_text(encoding='utf-8').strip()}")
    out_file = pathlib.Path(app.outdir) / "llms-full.txt"
    out_file.write_text("\n".join(chunks).strip() + "\n", encoding="utf-8")


def setup(app):
    app.connect("html-page-context", _edit_org_source)
    app.connect("build-finished", _write_llms_full)
