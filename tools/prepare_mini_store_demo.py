#!/usr/bin/env python3
"""Create a deterministic, audited overlay of the pinned Drogular Mini Store.

Do not change the pinned framework checkout or keep a divergent hand-copied Mini Store.
Fail closed if its expected service/session call sites change in a later release.
"""
import argparse
import json
import re
from pathlib import Path
import shutil
import sys

STORE_CALL = "context.requireService<MiniStoreStore>()"
STORE_REPLACE = "website::demo_runtime::demoStore(context)"
SESSION_CALLS = {
    "context.session()": "website::demo_runtime::demoCartSession(context)",
    "context.existingSession()": "website::demo_runtime::demoCartSession(context)",
    "MiniStoreCartSupport::existing(context)": "website::demo_runtime::demoCartSession(context)",
}
COOKIE_CHAIN = '.cookie("session_id", session->get("_id").value())'

# Fail-closed expectations from the last reviewed Mini Store adapter (v0.26.1).
# Revalidate these against v0.27.1 with the demo enabled before deployment.
# Intentionally require explicit review whenever upstream changes an access path.
EXPECTED_STORES = 19
EXPECTED_SESSIONS = {
    "context.session()": 1,
    "context.existingSession()": 2,
    "MiniStoreCartSupport::existing(context)": 2,
}


def generate(source: Path, destination: Path):
    source = source.resolve()
    destination = destination.resolve()
    if not (source / "main.cpp").is_file() or not (source / "data/mini_store_store.hpp").is_file():
        raise ValueError(f"Not a Mini Store source directory: {source}")
    if destination == source or source in destination.parents:
        raise ValueError("Output cannot modify pinned upstream source")
    if destination.exists():
        shutil.rmtree(destination)
    store_count = 0
    session_counts = {k: 0 for k in SESSION_CALLS}
    cookie_count = 0
    for upstream in source.rglob("*"):
        if not upstream.is_file():
            continue
        relative = upstream.relative_to(source)
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        if upstream.suffix != ".hpp":
            shutil.copyfile(upstream, target)
            continue
        data = upstream.read_text(encoding="utf-8")
        store_count += data.count(STORE_CALL)
        if STORE_CALL in data:
            data = data.replace(STORE_CALL, STORE_REPLACE)
        touched = STORE_REPLACE in data
        for original, replacement in SESSION_CALLS.items():
            session_counts[original] += data.count(original)
            if original in data:
                data = data.replace(original, replacement)
                touched = True
        cookie_count += data.count(COOKIE_CHAIN)
        if COOKIE_CHAIN in data:
            data = data.replace('return drogular::ActionResult::redirect(returnUrl)\n            ' + COOKIE_CHAIN + ';',
                                'return drogular::ActionResult::redirect(returnUrl);')
            # Keep the fail-closed check below if upstream formatting changes.
            touched = True
        if touched:
            if not data.startswith('#pragma once'):
                raise ValueError(f"Unexpected header format: {relative}")
            data = data.replace('#pragma once', '#pragma once\n#include "demo_runtime/demo_store_access.hpp"', 1)
        target.write_text(data, encoding="utf-8")
    main = (source / "main.cpp").read_text(encoding="utf-8")
    registration_counts = (main.count("app.page<"), main.count("app.get<"), main.count("app.action<"))
    if registration_counts != (15, 15, 7):
        raise ValueError(f"Upstream Mini Store routes changed: {registration_counts}; review demo wrappers")
    if store_count != EXPECTED_STORES or session_counts != EXPECTED_SESSIONS or cookie_count != 1:
        raise ValueError(f"Upstream Mini Store changed: store={store_count}, sessions={session_counts}, cookie={cookie_count}. Review all accesses before updating.")
    if COOKIE_CHAIN in (destination / 'features/cart/actions/add_to_cart_action.hpp').read_text():
        raise ValueError('Unpatched session_id cookie!')
    # Keep one audited Demo Controls source for both layouts. Insert it immediately
    # after <body> (outside the storefront/staff fragment targets), so navigation
    # and partial updates cannot remove it. Reset is a two-step <details> form.
    overlay_assets = Path(__file__).resolve().parent.parent / "src/demo_runtime/overlay"
    banner = (overlay_assets / "demo_controls.html").read_text(encoding="utf-8").strip()
    css_source = overlay_assets / "demo_controls.css"
    shutil.copyfile(css_source, destination / "public/demo-controls.css")
    for name in ("storefront.html", "staff.html"):
        template = destination / "templates/layouts" / name
        data = template.read_text(encoding="utf-8")
        if data.count("{{{ serviceWorkerRegistration }}}") != 1:
            raise ValueError(f"Cannot verify service worker removal in {name}")
        data = data.replace("{{{ serviceWorkerRegistration }}}", "")
        if data.count("</head>") != 1 or data.count("</body>") != 1:
            raise ValueError(f"Unexpected HTML layout: {name}")
        body_tags = list(re.finditer(r"<body\b[^>]*>", data))
        if len(body_tags) != 1 or "demo-toolbar" in data:
            raise ValueError(f"Cannot safely insert demo controls in {name}")
        data = data.replace("</head>",
            '    <link rel="stylesheet" href="/assets/demo-controls.css">\n</head>', 1)
        body_tag = re.search(r"<body\b[^>]*>", data)
        data = data[:body_tag.end()] + "\n" + banner + "\n" + data[body_tag.end():]
        template.write_text(data, encoding="utf-8")

    # Do not edit the pinned framework translations. The overlay contains the
    # existing catalogs plus the controls' labels in both supported languages.
    translations = {
        "en": {
            "demo.toolbar.label": "Demo controls",
            "demo.toolbar.title": "Interactive Demo",
            "demo.toolbar.description": "Temporary data · Your own session",
            "demo.toolbar.reset": "Reset Demo",
            "demo.toolbar.confirm_label": "Confirm demo reset",
            "demo.toolbar.confirm_message": "Reset products, orders and cart for this demo session? This cannot be undone.",
            "demo.toolbar.confirm_reset": "Confirm reset",
            "demo.toolbar.cancel_hint": "To cancel, click Reset Demo again.",
            "demo.toolbar.end": "End Session",
        },
        "de": {
            "demo.toolbar.label": "Demo-Steuerung",
            "demo.toolbar.title": "Interaktive Demo",
            "demo.toolbar.description": "Temporäre Daten · Eigene Sitzung",
            "demo.toolbar.reset": "Demo zurücksetzen",
            "demo.toolbar.confirm_label": "Zurücksetzen bestätigen",
            "demo.toolbar.confirm_message": "Produkte, Bestellungen und Warenkorb dieser Demo-Sitzung zurücksetzen? Dies kann nicht rückgängig gemacht werden.",
            "demo.toolbar.confirm_reset": "Zurücksetzen bestätigen",
            "demo.toolbar.cancel_hint": "Zum Abbrechen erneut auf Demo zurücksetzen klicken.",
            "demo.toolbar.end": "Sitzung beenden",
        },
    }
    for language, extra in translations.items():
        catalog = destination / "resources/localization" / f"{language}.json"
        data = json.loads(catalog.read_text(encoding="utf-8"))
        collision = data.keys() & extra.keys()
        if collision:
            raise ValueError(f"Upstream Mini Store already defines demo keys: {collision}")
        data.update(extra)
        catalog.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    (destination / "templates/demo_welcome.html").write_text('<!doctype html>\n<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">\n<title>Mini Store — Live Demo</title><link rel="stylesheet" href="/assets/storefront.css"></head>\n<body style="max-width:42rem;margin:5rem auto;padding:1.5rem;font-family:system-ui">\n<h1>Mini Store — Live Demo</h1>\n<p>This is an isolated, temporary demonstration. Changes, orders and cart data are discarded after 30 minutes.</p>\n<p>No payment processing takes place. Do not enter real personal information.</p>\n<form action="/demo/start" method="post"><button type="submit">Start my demo</button></form>\n</body></html>\n', encoding="utf-8")
    # Keep upstream publicly readable assets; do not allow private API pages
    # to be stored by a Service Worker from a previous deployment.
    print(f"Prepared {destination} ({store_count} store reads, {sum(session_counts.values())} cart sessions)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    options = parser.parse_args()
    try:
        generate(options.source, options.output)
    except (ValueError, OSError) as exc:
        print(f"Mini Store demo adaptation failed: {exc}", file=sys.stderr)
        sys.exit(1)
