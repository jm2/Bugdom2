#!/usr/bin/env python3
"""
Checks that Data/System/strings.csv lines up with the LocStrID enum.

LoadLocalizedStrings gives each non-empty CSV record the next LocStrID, so a
missing or reordered row silently shows the wrong text everywhere after it.
The anchors below sit around the touch-control strings added for the mobile
ports and the per-need key binding descriptions (indexed as
STR_KEYBINDING_DESCRIPTION_0 + need).
"""

import csv
from pathlib import Path
import re
import sys

NUM_LANGUAGES = 7		# en, fr, de, es, it, sv, nl

EXPECTED_ENGLISH = {
    "STR_LANGUAGE_NAME": "English",
    "STR_OK": "OK",
    "STR_BACK": "« Back",
    "STR_CONFIGURE_MOUSE": "Mouse controls",
    "STR_MOUSE_SENSITIVITY_8": "8/8",
    "STR_RESET_KEYBINDINGS": "Restore default configuration",
    "STR_KEYBINDING_DESCRIPTION_0": "Turn Left",
    "STR_KEYBINDING_DESCRIPTION_13": "Camera Right",
    "STR_CONFIGURE_TOUCH": "Touch Controls",
    "STR_TOUCH_OVERLAY_AUTO": "Auto",
    "STR_TOUCH_STICK_FLOATING": "Follows thumb",
    "STR_TOUCH_OPACITY_HIGH": "High",
    "STR_TOUCH_SIZE_LARGE": "Large",
    "STR_TOUCH_CAMERA_SWIPE": "Swipe to turn camera",
}

# New strings ship translated into every language.
FULLY_TRANSLATED_PREFIXES = ("STR_TOUCH_", "STR_CONFIGURE_TOUCH")


def fail(message: str) -> None:
    raise AssertionError(message)


def main() -> None:
    root = Path(sys.argv[1]).resolve()
    header = (root / "Source/Headers/localization.h").read_text(encoding="utf-8")

    try:
        enum_body = header.split("typedef enum LocStrID", 1)[1].split("NUM_LOCALIZED_STRINGS", 1)[0]
    except IndexError:
        fail("Could not find the LocStrID enum")

    string_ids = re.findall(r"^\s*([A-Z][A-Z0-9_]+)(?:\s*=\s*[^,]+)?\s*,", enum_body, flags=re.MULTILINE)
    if not string_ids or string_ids[0] != "STR_NULL":
        fail("LocStrID must begin with STR_NULL")
    if len(set(string_ids)) != len(string_ids):
        fail("LocStrID has duplicate names")

    with (root / "Data/System/strings.csv").open("r", encoding="utf-8-sig", newline="") as strings_file:
        localized_rows = [row for row in csv.reader(strings_file) if any(field for field in row)]

    expected_rows = len(string_ids) - 1  # STR_NULL has no CSV row.
    if len(localized_rows) != expected_rows:
        fail(f"strings.csv has {len(localized_rows)} localized rows, but LocStrID requires {expected_rows}")

    for row in localized_rows:
        if len(row) > NUM_LANGUAGES:
            fail(f"strings.csv row {row[0]!r} has {len(row)} columns, more than the {NUM_LANGUAGES} languages")

    for string_id, english in EXPECTED_ENGLISH.items():
        if string_id not in string_ids:
            fail(f"LocStrID has no {string_id}")
        row = localized_rows[string_ids.index(string_id) - 1]
        # A Windows checkout can turn the line break inside a quoted field into CRLF.
        text = row[0].replace("\r\n", "\n")
        if text != english:
            fail(f"{string_id} reads {text!r} in strings.csv, expected {english!r}")

    for index, string_id in enumerate(string_ids[1:]):
        if string_id.startswith(FULLY_TRANSLATED_PREFIXES):
            row = localized_rows[index]
            if len(row) != NUM_LANGUAGES or not all(field.strip() for field in row):
                fail(f"{string_id} is missing a translation: {row!r}")


if __name__ == "__main__":
    main()
