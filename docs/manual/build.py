"""Build the Vertex and OSASM user manual from numbered Markdown chapters."""

import argparse
import re
from pathlib import Path
from xml.sax.saxutils import escape

from reportlab.lib import colors
from reportlab.lib.pagesizes import letter
from reportlab.lib.styles import ParagraphStyle
from reportlab.pdfbase.pdfmetrics import stringWidth
from reportlab.platypus import PageBreak, Paragraph, Preformatted, SimpleDocTemplate, Spacer
from reportlab.platypus.tableofcontents import TableOfContents


MANUAL_DIR = Path(__file__).resolve().parent
REPO = MANUAL_DIR.parents[1]
OUTPUT = REPO / "Vertex-OSASM-User-Manual.pdf"
TITLE = "Vertex and OSASM User Manual"
WIDTH, HEIGHT = letter
MARGIN = 64
INK = colors.HexColor("#202A37")
MUTED = colors.HexColor("#4C5E6F")
ACCENT = colors.HexColor("#075D65")
RULE = colors.HexColor("#CFDBE0")
CODE = "Courier"
BACKTICK = "\x60"
FENCE = BACKTICK * 3

BODY = ParagraphStyle(
    "Body", fontName="Helvetica", fontSize=11, leading=15.2,
    textColor=INK, spaceAfter=8,
)
CHAPTER = ParagraphStyle(
    "Chapter", parent=BODY, fontName="Helvetica-Bold", fontSize=27,
    leading=31, spaceAfter=18, keepWithNext=True,
)
SECTION = ParagraphStyle(
    "Section", parent=BODY, fontName="Helvetica-Bold", fontSize=13,
    leading=17, textColor=ACCENT, spaceBefore=8, spaceAfter=4, keepWithNext=True,
)
BULLET = ParagraphStyle(
    "Bullet", parent=BODY, leftIndent=15, bulletIndent=2, spaceAfter=4,
)
LISTING = ParagraphStyle(
    "Listing", fontName="Courier-Bold", fontSize=9.2, leading=12.4, leftIndent=10,
    textColor=INK, spaceBefore=4, spaceAfter=10,
)
CONTENTS = ParagraphStyle(
    "Contents", parent=BODY, fontSize=13, leading=21,
    spaceBefore=7, spaceAfter=8, textColor=ACCENT,
)


def project_version():
    cmake = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"(?im)^\s*project\(\s*vertex\s+VERSION\s+(\d+\.\d+\.\d+)\b", cmake)
    if not match:
        raise ValueError("Could not find the Vertex project version in CMakeLists.txt")
    return match[1]


def inline(text):
    """Escape paragraph text and render backtick-delimited inline code."""
    return re.sub(
        rf"{BACKTICK}([^{BACKTICK}]+){BACKTICK}",
        lambda match: f'<font face="{CODE}" size="10" color="#075D65">{match[1]}</font>',
        escape(text),
    )


class Heading(Paragraph):
    def __init__(self, title, anchor, level):
        super().__init__(inline(title), CHAPTER if level == 0 else SECTION)
        self.title = title
        self.anchor = anchor
        self.level = level

    def draw(self):
        self.canv.bookmarkHorizontal(self.anchor, 0, self.height)
        super().draw()


class Manual(SimpleDocTemplate):
    def afterFlowable(self, flowable):
        if isinstance(flowable, Heading):
            self.canv.addOutlineEntry(
                flowable.title, flowable.anchor, flowable.level, closed=flowable.level == 0,
            )
            if flowable.level == 0:
                self.notify("TOCEntry", (0, escape(flowable.title), self.page, flowable.anchor))


class CodeBlock(Preformatted):
    def draw(self):
        self.canv.setFillColor(colors.HexColor("#EEF3F4"))
        self.canv.rect(0, -2, self.width, self.height + 4, fill=1, stroke=0)
        super().draw()


def chapter_flowables(path, number):
    lines = path.read_text(encoding="utf-8").splitlines()
    if not lines or not lines[0].startswith("# "):
        raise ValueError(f"{path.name} must begin with its chapter heading")

    yield Heading(f"{number}. {lines[0][2:]}", path.stem, 0)
    section = 0
    cursor = 1
    while cursor < len(lines):
        line = lines[cursor]
        cursor += 1
        if not line.strip():
            continue
        if line == "---":
            yield PageBreak()
        elif line.startswith("## "):
            section += 1
            yield Heading(line[3:], f"{path.stem}-{section}", 1)
        elif line.startswith("- "):
            yield Paragraph(inline(line[2:]), BULLET, bulletText="\u2022")
        elif line.startswith(FENCE):
            listing = []
            while cursor < len(lines) and lines[cursor] != FENCE:
                listing.append(lines[cursor])
                cursor += 1
            if cursor == len(lines):
                raise ValueError(f"{path.name} contains an unclosed code fence")
            for code_line in listing:
                usable_width = WIDTH - 2 * MARGIN - 12 - LISTING.leftIndent
                if stringWidth(code_line, LISTING.fontName, LISTING.fontSize) > usable_width:
                    raise ValueError(f"{path.name} contains a code line too wide for the page: {code_line}")
            yield CodeBlock("\n".join(listing), LISTING)
            cursor += 1
        elif line.startswith("#"):
            raise ValueError(f"{path.name} supports only one chapter heading and level-two sections")
        else:
            paragraph = [line.strip()]
            while cursor < len(lines) and lines[cursor].strip() and not lines[cursor].startswith(
                ("#", "- ", FENCE, "---")
            ):
                paragraph.append(lines[cursor].strip())
                cursor += 1
            yield Paragraph(inline(" ".join(paragraph)), BODY)


def cover(canvas, document):
    canvas.setFillColor(colors.HexColor("#102B3B"))
    canvas.rect(0, 0, WIDTH, HEIGHT, fill=1, stroke=0)
    canvas.setFillColor(colors.HexColor("#71DED2"))
    canvas.rect(MARGIN, 606, 48, 4, fill=1, stroke=0)
    canvas.setFont("Helvetica-Bold", 12)
    canvas.drawString(MARGIN, 576, f"FIRST EDITION  /  VERTEX {document.version}")
    canvas.setFillColor(colors.white)
    canvas.setFont("Helvetica-Bold", 48)
    canvas.drawString(MARGIN - 2, 506, "Vertex and OSASM")
    canvas.drawString(MARGIN - 2, 450, "User Manual")
    canvas.setStrokeColor(colors.HexColor("#49767E"))
    canvas.line(MARGIN, 400, WIDTH - MARGIN, 400)
    canvas.setFillColor(colors.HexColor("#DBEAEB"))
    canvas.setFont("Helvetica", 15)
    canvas.drawString(MARGIN, 366, "Assembling KASM and extending Vertex")
    canvas.setStrokeColor(colors.HexColor("#49767E"))
    canvas.line(MARGIN, 67, WIDTH - MARGIN, 67)
    canvas.setFont("Helvetica", 10)
    canvas.drawString(MARGIN, 46, "VERTEX DOCUMENTATION")


def page_furniture(canvas, document):
    canvas.setFillColor(MUTED)
    canvas.setFont("Helvetica-Bold", 9)
    canvas.drawString(MARGIN, 756, "VERTEX AND OSASM USER MANUAL")
    canvas.setFont("Helvetica", 9)
    canvas.drawRightString(WIDTH - MARGIN, 756, f"Vertex {document.version}")
    canvas.setStrokeColor(RULE)
    canvas.line(MARGIN, 744, WIDTH - MARGIN, 744)
    canvas.line(MARGIN, 48, WIDTH - MARGIN, 48)
    canvas.drawRightString(WIDTH - MARGIN, 32, str(document.page))
    if document.page > 2:
        canvas.setFillColor(ACCENT)
        canvas.drawString(MARGIN, 32, "Contents")
        canvas.linkRect("", "contents", (MARGIN, 29, MARGIN + 38, 41), relative=0, thickness=0)
    else:
        canvas.bookmarkPage("contents")
        canvas.addOutlineEntry("Contents", "contents", level=0)


def build(output, version):
    chapters = sorted(MANUAL_DIR.glob("chapters/[0-9][0-9]-*.md"))
    if not chapters:
        raise ValueError("No numbered manual chapters found")
    output.parent.mkdir(parents=True, exist_ok=True)
    document = Manual(
        str(output), pagesize=letter, title=TITLE, author="Vertex project",
        subject=f"First edition for Vertex {version}", invariant=1,
        leftMargin=MARGIN, rightMargin=MARGIN, topMargin=66, bottomMargin=63,
    )
    document.version = version
    contents = TableOfContents()
    contents.levelStyles = [CONTENTS]
    contents.dotsMinLevel = 0
    story = [Spacer(1, 1), PageBreak(), Paragraph("Contents", CHAPTER), contents]
    for number, path in enumerate(chapters, start=1):
        story.append(PageBreak())
        story.extend(chapter_flowables(path, number))
    document.multiBuild(story, onFirstPage=cover, onLaterPages=page_furniture)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    parser.add_argument("--expect-version", help="Fail if this differs from the CMake project version")
    args = parser.parse_args()
    version = project_version()
    if args.expect_version and args.expect_version != version:
        parser.error(f"expected Vertex {args.expect_version}, found {version}")
    build(args.output, version)
    print(f"Built Vertex {version} manual: {args.output.resolve()}")


if __name__ == "__main__":
    main()
