# News Fragments

Towncrier fragments live in this directory and use the type suffixes
configured in `towncrier.toml`: `security`, `removed`, `deprecated`, `added`,
`changed`, `fixed`, `dev`, and `misc`.

Use one fragment per user-facing change. The name begins with the number of the
issue, as in `42.fixed.md`, or with a `+` when there is none, as in
`+long-input-text.fixed.md`: Towncrier makes a link to an issue from every other
name.
