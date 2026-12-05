#!/usr/bin/env python3
"""Writes tests/data/real.pdf, the document the test pdf_real (R1) reads with a real PDFium. It is made by hand (no PDF library), so its content is known:

  page 1 (A4, 595 x 842)        "Exhaust test document", "The needle is on page one."; two links: an address (https://example.org/x) and a jump to page 3
  page 2 (Letter, rotated 90)   "Rotated second page"; a Launch link that must never be followed (and is reported as nothing)
  page 3 (A5, 420 x 595)        "Third page: needle, cafe with an accent (e acute), u umlaut and i umlaut"; a jump back to page 1
  title                         "Exhaust real test"
  outline                       Chapter one (page 1) > Section 1.1 (page 2); Chapter two (page 3); Web (an address, no page)
  catalog                       an OpenAction that runs JavaScript (and tries to open an address), which a build without V8 (and Exhaust) never runs
  privacy                       "http://127.0.0.1:00000/..." addresses in a link, a form submission, the page's own opening action and the script: the
                                test replaces the five zeros with the port of a listener on the loopback and checks that nothing ever connects

Usage: python3 tools/make_test_pdf.py [output]   (default tests/data/real.pdf)
"""
import sys

def build():
    objs = {}
    def put(n, body):
        objs[n] = body
    # fixed numbers
    CAT, PAGES, P1, P2, P3, C1, C2, C3, F1, INFO, OUT, O1, O11, O2, O3, A1, A2, A3, A4, A5, A6 = range(1, 22)
    put(CAT, "<< /Type /Catalog /Pages %d 0 R /Outlines %d 0 R /OpenAction << /S /JavaScript /JS (app.launchURL\\(\"http://127.0.0.1:00000/js\"\\)) >> >>" % (PAGES, OUT))
    put(PAGES, "<< /Type /Pages /Kids [%d 0 R %d 0 R %d 0 R] /Count 3 >>" % (P1, P2, P3))
    font = "/Resources << /Font << /F1 %d 0 R >> >>" % F1
    put(P1, "<< /Type /Page /Parent %d 0 R /MediaBox [0 0 595 842] %s /Contents %d 0 R /Annots [%d 0 R %d 0 R %d 0 R %d 0 R] /AA << /O << /S /URI /URI (http://127.0.0.1:00000/open) >> >> >>" % (PAGES, font, C1, A1, A2, A5, A6))
    put(P2, "<< /Type /Page /Parent %d 0 R /MediaBox [0 0 612 792] /Rotate 90 %s /Contents %d 0 R /Annots [%d 0 R] >>" % (PAGES, font, C2, A3))
    put(P3, "<< /Type /Page /Parent %d 0 R /MediaBox [0 0 420 595] %s /Contents %d 0 R /Annots [%d 0 R] >>" % (PAGES, font, C3, A4))
    def stream(s):
        return "<< /Length %d >>\nstream\n%s\nendstream" % (len(s), s)
    put(C1, stream("BT /F1 24 Tf 72 760 Td (Exhaust test document) Tj ET\nBT /F1 12 Tf 72 700 Td (The needle is on page one.) Tj ET\n"
                   "BT /F1 12 Tf 72 645 Td (A link to an address) Tj ET\nBT /F1 12 Tf 72 605 Td (A link to page three) Tj ET"))
    put(C2, stream("BT /F1 24 Tf 72 700 Td (Rotated second page) Tj ET\nBT /F1 12 Tf 72 640 Td (calc) Tj ET"))
    put(C3, stream("BT /F1 18 Tf 40 520 Td (Third page: needle, caf\\351 and \\374n\\357) Tj ET\nBT /F1 12 Tf 40 45 Td (Back to page one) Tj ET"))
    put(F1, "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>")
    put(INFO, "<< /Title (Exhaust real test) /Author (Exhaust) /Producer (tools/make_test_pdf.py) >>")
    put(OUT, "<< /Type /Outlines /First %d 0 R /Last %d 0 R /Count 4 >>" % (O1, O3))
    put(O1, "<< /Title (Chapter one) /Parent %d 0 R /Next %d 0 R /First %d 0 R /Last %d 0 R /Count 1 /Dest [%d 0 R /Fit] >>" % (OUT, O2, O11, O11, P1))
    put(O11, "<< /Title (Section 1.1) /Parent %d 0 R /Dest [%d 0 R /Fit] >>" % (O1, P2))
    put(O2, "<< /Title (Chapter two) /Parent %d 0 R /Prev %d 0 R /Next %d 0 R /Dest [%d 0 R /Fit] >>" % (OUT, O1, O3, P3))
    put(O3, "<< /Title (Web) /Parent %d 0 R /Prev %d 0 R /A << /S /URI /URI (https://example.org/outline) >> >>" % (OUT, O2))
    put(A1, "<< /Type /Annot /Subtype /Link /Rect [72 640 300 660] /Border [0 0 0] /A << /S /URI /URI (https://example.org/x) >> >>")
    put(A2, "<< /Type /Annot /Subtype /Link /Rect [72 600 300 620] /Border [0 0 0] /Dest [%d 0 R /Fit] >>" % P3)
    put(A3, "<< /Type /Annot /Subtype /Link /Rect [72 635 140 655] /Border [0 0 0] /A << /S /Launch /F (calc.exe) >> >>")
    put(A4, "<< /Type /Annot /Subtype /Link /Rect [40 40 200 60] /Border [0 0 0] /A << /S /GoTo /D [%d 0 R /Fit] >> >>" % P1)
    put(A5, "<< /Type /Annot /Subtype /Link /Rect [72 560 300 580] /Border [0 0 0] /A << /S /SubmitForm /F (http://127.0.0.1:00000/submit) >> >>")
    put(A6, "<< /Type /Annot /Subtype /Link /Rect [72 520 300 540] /Border [0 0 0] /A << /S /URI /URI (http://127.0.0.1:00000/uri) >> >>")
    out = bytearray(b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n")
    offs = {}
    for n in sorted(objs):
        offs[n] = len(out)
        out += ("%d 0 obj\n%s\nendobj\n" % (n, objs[n])).encode("latin-1")
    # the info dictionary is object INFO
    xref = len(out)
    top = max(objs) + 1
    out += ("xref\n0 %d\n0000000000 65535 f \n" % top).encode()
    for n in range(1, top):
        out += ("%010d 00000 n \n" % offs[n]).encode()
    out += ("trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (top, CAT, INFO, xref)).encode()
    return bytes(out)

if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else "tests/data/real.pdf"
    open(path, "wb").write(build())
