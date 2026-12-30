#!/bin/sh

cd "${0%/*}/.." || exit 1

PY_BIN="$(command -v python3 || command -v python)"
if [ -f tools/DoxygenMdFilter.py ] && [ -n "${PY_BIN}" ]; then
    "${PY_BIN}" tools/DoxygenMdFilter.py --apply
    trap "\"${PY_BIN}\" tools/DoxygenMdFilter.py --restore" EXIT INT TERM
fi
if ! command -v doxygen >/dev/null 2>&1 ; then
   echo "ERROR: doxygen not found on PATH. Install Doxygen and retry."
   exit 1
fi

DOXY_VER="$(doxygen --version | awk '{print $1}')"
DOXY_MAJOR="$(printf '%s' "$DOXY_VER" | cut -d. -f1)"
DOXY_MINOR="$(printf '%s' "$DOXY_VER" | cut -d. -f2)"

echo "Generating documentation with Doxygen..."
if [ "$DOXY_MAJOR" -gt 1 ] || { [ "$DOXY_MAJOR" -eq 1 ] && [ "$DOXY_MINOR" -ge 13 ]; }; then
   (cat Doxyfile; printf '\nIMPLICIT_DIR_DOCS = NO\n') | doxygen -
else
   doxygen Doxyfile
fi
if [ $? -ne 0 ] ; then
   echo "ERROR: Doxygen failed."
   exit 1
fi

if [ -f doc/html/index.html ] ; then
   echo "Documentation: doc/html/index.html"
else
   echo "WARNING: doc/html/index.html not found."
fi

exit 0
