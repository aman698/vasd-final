"""Builds the VASD documents on the company letterhead:

    "VSDS PROTOCOL_AIPL.pdf"  from protocol.html    (for engineers)
    "VASD User Guide.pdf"     from user_guide.html  (for users, with pictures)

Edit the .html file, then run from the sketch folder:

    python tools/protocol/make_protocol_pdf.py               both documents
    python tools/protocol/make_protocol_pdf.py guide         one of them (protocol or guide)
    python tools/protocol/make_protocol_pdf.py guide out.pdf to another file

The pictures of the display in the user guide come from make_guide_images.py;
run it again after changing the display's layout or fonts.

Microsoft Edge (or Chrome) turns the HTML into PDF pages, and each page is
laid over the letterhead (letterhead.jpg, taken from the first version of
the protocol document). Needs pypdf.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from pypdf import PdfReader, PdfWriter

HERE = Path(__file__).resolve().parent
SKETCH = HERE.parent.parent
DOCS = {
    "protocol": ("protocol.html", "VSDS PROTOCOL_AIPL.pdf", "VASD Communication Protocol",
                 "Vehicle Actuated Speed Display - TCP/IP commands"),
    "guide": ("user_guide.html", "VASD User Guide.pdf", "VASD User Guide",
              "Vehicle Actuated Speed Display - how to use the display"),
}
BROWSERS = [
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Google\Chrome\Application\chrome.exe",
]


def print_to_pdf(browser, html, pdf, profile):
    subprocess.run(
        [browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
         "--allow-file-access-from-files",
         f"--user-data-dir={profile}", f"--print-to-pdf={pdf}", html.as_uri()],
        check=True, capture_output=True, timeout=180)
    if not pdf.exists():
        sys.exit(f"The browser did not write {pdf}")


def build(browser, doc, output, tmp):
    html, _, title, subject = DOCS[doc]
    letterhead_pdf = tmp / "letterhead.pdf"
    content_pdf = tmp / f"{doc}.pdf"
    if not letterhead_pdf.exists():
        print_to_pdf(browser, HERE / "letterhead.html", letterhead_pdf, tmp / "profile")
    print_to_pdf(browser, HERE / html, content_pdf, tmp / "profile")

    letterhead = PdfReader(letterhead_pdf).pages[0]
    writer = PdfWriter()
    for content in PdfReader(content_pdf).pages:
        page = writer.add_blank_page(width=letterhead.mediabox.width,
                                     height=letterhead.mediabox.height)
        page.merge_page(letterhead)
        page.merge_page(content)
    writer.add_metadata({"/Title": title, "/Subject": subject})
    with open(output, "wb") as f:
        writer.write(f)
    print(f"{output}: {len(writer.pages)} pages")


def main():
    args = sys.argv[1:]
    if args and args[0] not in DOCS:
        sys.exit(f"Unknown document {args[0]!r}: use one of {', '.join(DOCS)}")
    docs = [args[0]] if args else list(DOCS)
    browser = next((b for b in BROWSERS if os.path.exists(b)), None)
    if browser is None:
        sys.exit("Microsoft Edge or Google Chrome is needed to make the PDF.")

    with tempfile.TemporaryDirectory() as tmp:
        for doc in docs:
            output = Path(args[1]) if len(args) > 1 else SKETCH / DOCS[doc][1]
            build(browser, doc, output, Path(tmp))


if __name__ == "__main__":
    main()
