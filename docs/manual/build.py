"""Build the Vertex and KASM user manual from numbered Markdown chapters."""

import argparse
import re
from pathlib import Path
from xml.sax.saxutils import escape

from reportlab.lib import colors
from reportlab.lib.pagesizes import letter
from reportlab.lib.styles import ParagraphStyle
from reportlab.pdfbase.pdfdoc import PDFString
from reportlab.pdfbase.pdfmetrics import stringWidth
from reportlab.platypus import (
    CondPageBreak, Flowable, Image, PageBreak, Paragraph, SimpleDocTemplate, Spacer, Table,
)
from reportlab.platypus.tableofcontents import TableOfContents


MANUAL_DIR = Path(__file__).resolve().parent
REPO = MANUAL_DIR.parents[1]
OUTPUT = REPO / "Vertex-KASM-User-Manual.pdf"
TITLE = "Vertex and KASM User Manual"
WIDTH, HEIGHT = letter
MARGIN = 54
FRAME_INSET = 6  # SimpleDocTemplate's frame padding
TEXT_WIDTH = WIDTH - 2 * (MARGIN + FRAME_INSET)
NAVY = colors.HexColor("#102638")
INK = colors.HexColor("#1D2B38")
MUTED = colors.HexColor("#475A6B")
ACCENT = colors.HexColor("#00626A")
RULE = colors.HexColor("#C8D6DF")
PANEL = colors.HexColor("#EDF4F7")
MINT = colors.HexColor("#91E2D6")
PALE = colors.HexColor("#E0EEF4")
CODE = "Courier"
BACKTICK = "\x60"
FENCE = BACKTICK * 3

BODY = ParagraphStyle(
    "Body", fontName="Helvetica", fontSize=11.2, leading=15,
    textColor=INK, spaceAfter=6, allowWidows=False, allowOrphans=False,
)
CHAPTER = ParagraphStyle(
    "Chapter", parent=BODY, fontName="Helvetica-Bold", fontSize=24,
    leading=29, spaceBefore=16, spaceAfter=13, keepWithNext=True,
)
SECTION = ParagraphStyle(
    "Section", parent=BODY, fontName="Helvetica-Bold", fontSize=13,
    leading=17, textColor=ACCENT, spaceBefore=8, spaceAfter=3, keepWithNext=True,
)
BULLET = ParagraphStyle(
    "Bullet", parent=BODY, leftIndent=15, bulletIndent=2, spaceAfter=4,
)
CONTENTS_TITLE = ParagraphStyle(
    "ContentsTitle", parent=CHAPTER, spaceBefore=0, spaceAfter=10,
)
CONTENTS = ParagraphStyle(
    "Contents", parent=BODY, fontSize=13, leading=29, spaceAfter=6, textColor=ACCENT,
)
CODE_LABELS = {"asm": "KASM", "powershell": "PowerShell", "sh": "Shell"}
CAPTION = ParagraphStyle(
    "Caption", parent=BODY, fontSize=10.4, leading=14.4, spaceAfter=6,
)
CREDIT = ParagraphStyle(
    "Credit", parent=CAPTION, fontSize=9.3, leading=13, textColor=MUTED,
)
IMAGE_MARKUP = re.compile(r'^!\[([^\]]+)\]\((\S+) "([^"]+)"\)$')
INLINE_MARKUP = re.compile(
    rf"{BACKTICK}([^{BACKTICK}]+){BACKTICK}|\[([^\]]+)\]\((https?://\S+?)\)"
    r"|(https?://[^\s<>]+(?<![.,!?;:]))"
)


def project_version():
    cmake = (REPO / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"(?im)^\s*project\(\s*vertex\s+VERSION\s+(\d+\.\d+\.\d+)\b", cmake)
    if not match:
        raise ValueError("Could not find the Vertex project version in CMakeLists.txt")
    return match[1]


def inline(text):
    """Escape prose, inline code, and web links for ReportLab paragraphs."""
    def render(match):
        if match[1] is not None:
            return f'<font face="{CODE}" size="10.4" color="#00626A">{escape(match[1])}</font>'
        url = escape(match[3] or match[4], {'"': "&quot;"})
        label = escape(match[2]) if match[2] else url
        return f'<link href="{url}" color="#00626A"><u>{label}</u></link>'

    parts = []
    cursor = 0
    for match in INLINE_MARKUP.finditer(text):
        parts.extend((escape(text[cursor:match.start()]), render(match)))
        cursor = match.end()
    parts.append(escape(text[cursor:]))
    return "".join(parts)


class Heading(Paragraph):
    def __init__(self, title, anchor, level):
        text = inline(title)
        if level == 0:
            number, _, name = text.partition(". ")
            text = f'<font face="{CODE}-Bold" size="15" color="#00626A">{number.zfill(2)}</font> &nbsp;{name}'
        super().__init__(text, CHAPTER if level == 0 else SECTION)
        self.title = title
        self.anchor = anchor
        self.level = level

    def draw(self):
        self.canv.bookmarkHorizontal(self.anchor, 0, self.height)
        if self.level == 0:
            self.canv.setStrokeColor(RULE)
            self.canv.line(0, -4, self.width, -4)
        super().draw()


class Manual(SimpleDocTemplate):
    def afterFlowable(self, flowable):
        if isinstance(flowable, Heading):
            self.canv.addOutlineEntry(
                flowable.title, flowable.anchor, flowable.level, closed=flowable.level == 0,
            )
            if flowable.level == 0:
                self.notify("TOCEntry", (0, escape(flowable.title), self.page, flowable.anchor))


class CodeBlock(Flowable):
    horizontal_padding = 12
    vertical_padding = 8
    font = "Courier-Bold"
    font_size = 9.5
    line_height = 12
    label_height = 13
    spaceBefore = 2
    spaceAfter = 8

    def __init__(self, lines, language, source_name):
        super().__init__()
        self.lines = lines
        self.label = CODE_LABELS.get(language)
        self.height = self.vertical_padding * 2 + len(lines) * self.line_height
        if self.label:
            self.height += self.label_height
        for line in lines:
            if stringWidth(line, self.font, self.font_size) > TEXT_WIDTH - 2 * self.horizontal_padding:
                raise ValueError(f"{source_name} contains a code line too wide for the page: {line}")

    def wrap(self, available_width, available_height):
        self.width = available_width
        return self.width, self.height

    def draw(self):
        canvas = self.canv
        canvas.setFillColor(PANEL)
        canvas.rect(0, 0, self.width, self.height, fill=1, stroke=0)
        canvas.setFillColor(ACCENT)
        canvas.rect(0, 0, 2, self.height, fill=1, stroke=0)
        baseline = self.height - self.vertical_padding - self.font_size
        if self.label:
            canvas.setFont("Helvetica-Bold", 9)
            canvas.drawString(self.horizontal_padding, baseline, self.label)
            baseline -= self.label_height
        canvas.setFillColor(INK)
        canvas.setFont(self.font, self.font_size)
        for line in self.lines:
            canvas.drawString(self.horizontal_padding, baseline, line)
            baseline -= self.line_height


class FigureImage(Image):
    def __init__(self, path, description):
        super().__init__(str(path), width=84, height=72, kind="proportional")
        self.description = description

    def draw(self):
        alt = PDFString(self.description).format(self.canv._doc).decode("ascii")
        self.canv.addLiteral(f"/Figure << /Alt {alt} >> BDC")
        super().draw()
        self.canv.addLiteral("EMC")


def figure(path, description, caption, credit):
    image = FigureImage(path, description)
    caption_text = Paragraph(inline(caption), CAPTION)
    credit_text = Paragraph(inline(credit), CREDIT)
    return Table(
        [[image, [caption_text, credit_text]]],
        colWidths=[110, TEXT_WIDTH - 110],
        style=[
            ("BACKGROUND", (0, 0), (-1, -1), PANEL),
            ("VALIGN", (0, 0), (-1, -1), "MIDDLE"),
            ("LEFTPADDING", (0, 0), (-1, -1), 12),
            ("RIGHTPADDING", (0, 0), (-1, -1), 12),
            ("TOPPADDING", (0, 0), (-1, -1), 7),
            ("BOTTOMPADDING", (0, 0), (-1, -1), 7),
        ],
        spaceBefore=3, spaceAfter=7,
    )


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
        elif line.startswith("!["):
            match = IMAGE_MARKUP.fullmatch(line)
            if not match or cursor == len(lines) or not lines[cursor].startswith("Photo: "):
                raise ValueError(f"{path.name} requires a description, caption, and photo credit")
            description, image_path, caption = match.groups()
            yield figure(path.parent / image_path, description, caption, lines[cursor])
            cursor += 1
        elif line.startswith(FENCE):
            listing = []
            while cursor < len(lines) and lines[cursor] != FENCE:
                listing.append(lines[cursor])
                cursor += 1
            if cursor == len(lines):
                raise ValueError(f"{path.name} contains an unclosed code fence")
            yield CodeBlock(listing, line[len(FENCE):].strip(), path.name)
            cursor += 1
        elif line.startswith("#"):
            raise ValueError(f"{path.name} supports only one chapter heading and level-two sections")
        else:
            paragraph = [line.strip()]
            while cursor < len(lines) and lines[cursor].strip() and not lines[cursor].startswith(
                ("#", "- ", FENCE, "---", "![")
            ):
                paragraph.append(lines[cursor].strip())
                cursor += 1
            flowable = Paragraph(inline(" ".join(paragraph)), BODY)
            next_content = next((item for item in lines[cursor:] if item.strip()), "")
            if next_content.startswith(FENCE):
                flowable.keepWithNext = True
            yield flowable


def cover(canvas, document):
    left = MARGIN + FRAME_INSET
    right = WIDTH - left
    canvas.setFillColor(NAVY)
    canvas.rect(0, HEIGHT - 307, WIDTH, 307, fill=1, stroke=0)
    canvas.setFillColor(MINT)
    canvas.setFont("Helvetica-Bold", 11)
    canvas.drawString(left, 729, f"VERTEX {document.version}")
    canvas.setFillColor(colors.white)
    canvas.setFont("Helvetica-Bold", 43)
    canvas.drawString(left - 2, 679, "Vertex and KASM")
    canvas.drawString(left - 2, 629, "User Manual")
    canvas.setFillColor(PALE)
    canvas.setFont("Helvetica", 14)
    canvas.drawString(left, 597, "Getting started with Ken’s Assembly Language and KASM using Vertex")

    canvas.setStrokeColor(colors.HexColor("#467282"))
    canvas.line(left, 571, right, 571)
    canvas.setFillColor(MINT)
    canvas.setFont(CODE, 10)
    canvas.drawString(left, 549, "hello.asm")
    canvas.drawString(right - 154, 549, "hello.bin")
    canvas.setFillColor(colors.white)
    canvas.setFont(CODE, 12)
    canvas.drawString(left, 530, "mov al, 42")
    canvas.drawString(left, 514, "nop")
    canvas.setStrokeColor(MINT)
    canvas.line(280, 525, 344, 525)
    canvas.line(339, 529, 344, 525)
    canvas.line(339, 521, 344, 525)
    for index, byte in enumerate(("B0", "2A", "90")):
        x = right - 154 + index * 53
        canvas.setFillColor(colors.HexColor("#224459"))
        canvas.rect(x, 510, 48, 28, fill=1, stroke=0)
        canvas.setFillColor(colors.white)
        canvas.setFont(f"{CODE}-Bold", 14)
        canvas.drawCentredString(x + 24, 519, byte)

    canvas.bookmarkPage("contents")
    canvas.addOutlineEntry("Contents", "contents", level=0)
    footer(canvas, document)


def page_furniture(canvas, document):
    left = MARGIN + FRAME_INSET
    right = WIDTH - left
    canvas.setFillColor(ACCENT)
    canvas.rect(left, 752, 14, 3, fill=1, stroke=0)
    canvas.setFillColor(MUTED)
    canvas.setFont("Helvetica-Bold", 9)
    canvas.drawString(left + 23, 750, "VERTEX AND KASM USER MANUAL")
    canvas.setFont("Helvetica", 9)
    canvas.drawRightString(right, 750, f"Vertex {document.version}")
    canvas.setStrokeColor(RULE)
    canvas.line(left, 738, right, 738)
    footer(canvas, document)


def footer(canvas, document):
    left = MARGIN + FRAME_INSET
    right = WIDTH - left
    canvas.setStrokeColor(RULE)
    canvas.line(left, 45, right, 45)
    canvas.setFont("Helvetica", 9)
    canvas.setFillColor(MUTED)
    canvas.drawRightString(right, 29, str(document.page))
    if document.page > 1:
        canvas.setFillColor(ACCENT)
        canvas.drawString(left, 29, "Back to contents")
        width = stringWidth("Back to contents", "Helvetica", 9)
        canvas.linkRect("", "contents", (left, 25, left + width, 42), relative=0, thickness=0)


def build(output, version):
    chapters = sorted(MANUAL_DIR.glob("chapters/[0-9][0-9]-*.md"))
    if not chapters:
        raise ValueError("No numbered manual chapters found")
    output.parent.mkdir(parents=True, exist_ok=True)
    document = Manual(
        str(output), pagesize=letter, title=TITLE, author="Vertex project",
        subject=f"User manual for Vertex {version}", invariant=1,
        leftMargin=MARGIN, rightMargin=MARGIN, topMargin=62, bottomMargin=51,
    )
    document.version = version
    contents = TableOfContents()
    contents.levelStyles = [CONTENTS]
    contents.dotsMinLevel = 0
    story = [Spacer(1, 257), Paragraph("Contents", CONTENTS_TITLE), contents, PageBreak()]
    for number, path in enumerate(chapters, start=1):
        story.append(CondPageBreak(220))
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
