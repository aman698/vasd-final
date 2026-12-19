"""Builds "VSDS PROTOCOL_AIPL.pdf", the VASD protocol document, on the
company letterhead.

Edit protocol.html, then run from the sketch folder:

    python tools/protocol/make_protocol_pdf.py [output.pdf]

Microsoft Edge (or Chrome) turns protocol.html into PDF pages, and each page
is laid over the letterhead (letterhead.jpg, taken from the first version of
the document). Needs pypdf.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from pypdf import PdfReader, PdfWriter

HERE = Path(__file__).resolve().parent
DEFAULT_OUTPUT = HERE.parent.parent / "VSDS PROTOCOL_AIPL.pdf"
BROWSERS = [
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Google\Chrome\Application\chrome.exe",
]


def print_to_pdf(browser, html, pdf, profile):
    subprocess.run(
        [browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
         f"--user-data-dir={profile}", f"--print-to-pdf={pdf}", html.as_uri()],
        check=True, capture_output=True, timeout=180)
    if not pdf.exists():
        sys.exit(f"The browser did not write {pdf}")


def main():
    output = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_OUTPUT
    browser = next((b for b in BROWSERS if os.path.exists(b)), None)
    if browser is None:
        sys.exit("Microsoft Edge or Google Chrome is needed to make the PDF.")

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        letterhead_pdf = tmp / "letterhead.pdf"
        content_pdf = tmp / "content.pdf"
        print_to_pdf(browser, HERE / "letterhead.html", letterhead_pdf, tmp / "profile")
        print_to_pdf(browser, HERE / "protocol.html", content_pdf, tmp / "profile")

        letterhead = PdfReader(letterhead_pdf).pages[0]
        writer = PdfWriter()
        for content in PdfReader(content_pdf).pages:
            page = writer.add_blank_page(width=letterhead.mediabox.width,
                                         height=letterhead.mediabox.height)
            page.merge_page(letterhead)
            page.merge_page(content)
        writer.add_metadata({"/Title": "VASD Communication Protocol",
                             "/Subject": "Vehicle Actuated Speed Display - TCP/IP commands"})
        with open(output, "wb") as f:
            writer.write(f)
    print(f"{output}: {len(writer.pages)} pages")


if __name__ == "__main__":
    main()
