#!/usr/bin/env python3
"""Return 0 when namespace/component version appears in the ESP Component Registry API."""
from __future__ import annotations

import argparse
import json
import sys
import time
import urllib.error
import urllib.request

API = "https://components.espressif.com/api/components/{namespace}/{component}"


def fetch_versions(namespace: str, component: str) -> set[str]:
    url = API.format(namespace=namespace, component=component)
    req = urllib.request.Request(
        url,
        headers={
            "Accept": "application/json",
            "Cache-Control": "no-cache",
            "Pragma": "no-cache",
        },
    )
    with urllib.request.urlopen(req, timeout=90) as resp:
        payload = json.load(resp)
    return {item["version"] for item in payload.get("versions", []) if "version" in item}


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("namespace")
    parser.add_argument("component")
    parser.add_argument("version")
    parser.add_argument("--attempts", type=int, default=24)
    parser.add_argument("--sleep-sec", type=float, default=20.0)
    args = parser.parse_args()

    for attempt in range(1, args.attempts + 1):
        try:
            versions = fetch_versions(args.namespace, args.component)
            if args.version in versions:
                print(
                    f"Registry lists {args.namespace}/{args.component} {args.version} "
                    f"(attempt {attempt}/{args.attempts})"
                )
                return 0
            print(
                f"Waiting for registry to index {args.version} "
                f"({attempt}/{args.attempts}); API has {len(versions)} version(s), "
                f"latest={next(iter(sorted(versions, reverse=True)), '?')}"
            )
        except (urllib.error.URLError, json.JSONDecodeError, KeyError) as exc:
            print(f"Registry poll {attempt}/{args.attempts} failed: {exc}")

        if attempt < args.attempts:
            time.sleep(args.sleep_sec)

    print(
        f"::error::Version {args.version} is not on the ESP Component Registry "
        f"(namespace={args.namespace}, component={args.component}).",
        file=sys.stderr,
    )
    return 1


if __name__ == "__main__":
    sys.exit(main())