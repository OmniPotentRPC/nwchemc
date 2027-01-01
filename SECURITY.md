# Security policy

## Supported versions

Security fixes are released through normal semantic-version tags.

| Version | Supported |
| ------- | --------- |
| Newest `vX.Y.Z` tag on `main` | Yes |
| Older versions | No; please upgrade to the newest tag |

## Reporting a vulnerability

Email security-sensitive reports to the maintainer address in the repository
metadata. Include the affected commit or tag, platform, compiler, NWChem build
details, and a minimal reproducer when one is available.

Omit credentials, proprietary molecular data, and machine-local paths
unrelated to the reproducer.

## Security boundary

`nwchemc` accepts Cap'n Proto messages from callers and converts them to an
NWChem input/configuration for an in-process NWChem run. Treat untrusted input
as untrusted code for the NWChem engine: any caller supplying arbitrary NWChem
input stanzas controls file paths, scratch locations, memory settings, and
module operations exposed by the linked NWChem build.
