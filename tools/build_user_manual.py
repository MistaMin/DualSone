#!/usr/bin/env python3
"""Builds output/pdf/DualSone-User-Manual.pdf from docs/USER_MANUAL.md and docs/images.

The parameter reference is generated from the parameter table in src/params.rs, so it cannot go stale.
"""
import re
from pathlib import Path
from xml.sax.saxutils import escape
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import mm
from reportlab.platypus import HRFlowable, Image, KeepTogether, PageBreak, Paragraph, SimpleDocTemplate, Spacer, Table, TableStyle
from reportlab.platypus.tableofcontents import TableOfContents
from PIL import Image as PILImage

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r'^version = "([^"]+)"', (ROOT / 'Cargo.toml').read_text(), re.M).group(1)
PRODUCT = 'DualSone'
DOC = ROOT / 'docs'
OUT = ROOT / f'output/pdf/{PRODUCT}-User-Manual.pdf'
NAVY = colors.HexColor('#141c2b')
GREY = colors.HexColor('#566470')
ACCENT = colors.HexColor('#00b8d4')
PANEL = colors.HexColor('#eaf6f8')


def read_parameters():
    """[(group, [(name, range or choices, default)])], groups in order of first appearance, rows in table order.

    Parameters added later sit at the end of the table (so sessions keep their order) but belong to their group."""
    text = (ROOT / 'src/params.rs').read_text()
    entry = re.compile(r'^\s*ids\((?:skewed\()?(?:ParamInfo::new|float)\("(\w+)", "([^"]+)", ([-\d.]+), ([-\d.]+), ([-\d.]+)(?:, Unit::(\w+))?\)(.*)$', re.M)
    units = {'lufs': 'LUFS', 'db': 'dB', 'percent': '%', 'ratio': ':1', 'ms': 'ms'}  # the value text each control uses
    groups = {}
    for pid, name, lo, hi, default, kind, rest in entry.findall(text):
        num = lambda v: ('%g' % float(v))
        group = 'Slow engine (loudness)' if pid.startswith('slow') else 'Fast engine (crest)' if pid.startswith('fast') else 'Main'
        if kind == 'Choice':
            items = re.findall(r'"([^"]*)"', re.search(r'with_choices\(&\[([^\]]*)\]', rest).group(1))
            row = (name, ', '.join(items), items[int(float(default))])
        elif kind == 'Toggle':
            row = (name, 'Off / On', 'On' if float(default) > 0.5 else 'Off')
        else:
            unit = units[re.search(r'with_text\((\w+)', rest).group(1)]
            u = (' ' + unit) if not unit.startswith(':') else unit
            row = (name, f'{num(lo)} to {num(hi)}{u}', f'{num(default)}{u}')
        groups.setdefault(group, []).append(row)
    if sum(len(rows) for rows in groups.values()) != len(re.findall(r'^\s*ids\(', text, re.M)):
        raise SystemExit('src/params.rs: a parameter was not parsed; fix the pattern before publishing the manual')
    return list(groups.items())


def parameter_section(styles):
    heading = Paragraph("Parameter reference", styles['h2'])
    heading.tocText = "Parameter reference"
    items = [PageBreak(), heading]
    items.append(Paragraph("Every host-automatable parameter, its range and its default value.", styles['body']))
    for title, params in read_parameters():
        rows = [["Parameter", "Range / choices", "Default"]]
        for name, rng, default in params:
            rows.append([Paragraph(escape(name), styles['cell']), Paragraph(escape(rng), styles['cell']), Paragraph(escape(default), styles['cell'])])
        table = Table(rows, colWidths=[52 * mm, 90 * mm, 28 * mm], repeatRows=1)
        table.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, 0), NAVY), ('TEXTCOLOR', (0, 0), (-1, 0), colors.white),
                                   ('GRID', (0, 0), (-1, -1), 0.3, GREY), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
                                   ('FONTSIZE', (0, 0), (-1, 0), 9)]))
        items += [Paragraph(title, styles['h3']), table, Spacer(1, 4 * mm)]
    return items


class ManualDoc(SimpleDocTemplate):
    # Level-2 headings feed the table of contents (page numbers are filled on the second pass).
    def afterFlowable(self, flowable):
        if getattr(flowable, 'tocText', None):
            self.notify('TOCEntry', (0, flowable.tocText, self.page))


def callout(text, styles):
    box = Table([[Paragraph(inline(text), styles['callout'])]], colWidths=[170 * mm])
    box.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, -1), PANEL), ('LINEBEFORE', (0, 0), (0, -1), 3, ACCENT),
                             ('LEFTPADDING', (0, 0), (-1, -1), 10), ('RIGHTPADDING', (0, 0), (-1, -1), 8),
                             ('TOPPADDING', (0, 0), (-1, -1), 6), ('BOTTOMPADDING', (0, 0), (-1, -1), 6)]))
    return [box, Spacer(1, 3 * mm)]


def inline(text):
    text = escape(text)
    text = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', text)
    text = re.sub(r'\*(.+?)\*', r'<i>\1</i>', text)
    text = re.sub(r'`(.+?)`', r'<font face="Courier">\1</font>', text)
    return text


def main():
    base = getSampleStyleSheet()
    styles = {
        'title': ParagraphStyle('title', parent=base['Title'], fontSize=26, textColor=NAVY, spaceAfter=8),
        'h2': ParagraphStyle('h2', parent=base['Heading2'], fontSize=16, textColor=NAVY, spaceBefore=12, spaceAfter=6, keepWithNext=1),
        'h3': ParagraphStyle('h3', parent=base['Heading3'], fontSize=12, textColor=NAVY, spaceBefore=8, spaceAfter=4, keepWithNext=1),
        'body': ParagraphStyle('body', parent=base['BodyText'], fontSize=10, leading=14, spaceAfter=5),
        'bullet': ParagraphStyle('bullet', parent=base['BodyText'], fontSize=10, leading=14, leftIndent=14, bulletIndent=2, spaceAfter=3),
        'cell': ParagraphStyle('cell', parent=base['BodyText'], fontSize=8.5, leading=11),
        'callout': ParagraphStyle('callout', parent=base['BodyText'], fontSize=9.5, leading=13),
        'tagline': ParagraphStyle('tagline', parent=base['BodyText'], fontSize=12, leading=17, textColor=GREY, spaceAfter=10),
        'toc': ParagraphStyle('toc', parent=base['BodyText'], fontSize=10.5, leading=17),
        'caption': ParagraphStyle('caption', parent=base['BodyText'], fontSize=8.5, leading=11, textColor=GREY, alignment=1),
    }
    toc = TableOfContents()
    toc.levelStyles = [styles['toc']]
    flow = []
    cover = False
    lines = (DOC / 'USER_MANUAL.md').read_text().splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        if line.startswith('# '):
            # The version comes from Cargo.toml only: the Markdown title names the product, the PDF adds the version.
            title = line[2:]
            if re.search(r'\d+\.\d+', title) or not title.startswith(PRODUCT + ' '):
                raise SystemExit(f'USER_MANUAL.md: the title must be "{PRODUCT} User Manual" without a version (Cargo.toml gives it)')
            flow.append(Spacer(1, 6 * mm))
            flow.append(Paragraph(inline(f'{PRODUCT} {VERSION}' + title[len(PRODUCT):]), styles['title']))
            flow.append(HRFlowable(width='100%', thickness=2, color=ACCENT, spaceAfter=8))
            cover = True
        elif line.startswith('## '):
            heading = Paragraph(inline(line[3:]), styles['h2'])
            heading.tocText = re.sub(r'<.*?>', '', inline(line[3:]))
            flow.append(heading)
        elif line.startswith('### '):
            flow.append(Paragraph(inline(line[4:]), styles['h3']))
        elif line.startswith('<!-- TOC -->'):
            flow += [Paragraph('Contents', styles['h2']), toc, PageBreak()]
        elif line.startswith('> '):
            flow += callout(line[2:], styles)
        elif line.startswith('<!-- PARAMETERS -->'):
            flow += parameter_section(styles)
        elif line.startswith('!['):
            m = re.match(r'!\[(.*?)\]\((.*?)\)', line)
            path = DOC / m.group(2)
            if not path.exists():
                raise SystemExit(f'USER_MANUAL.md: image not found: {path}')
            w, h = PILImage.open(path).size
            width = 170 * mm
            flow.append(KeepTogether([Image(str(path), width=width, height=width * h / w), Paragraph(inline(m.group(1)), styles['caption']), Spacer(1, 3 * mm)]))
        elif line.startswith('|'):
            first = i + 1
            rows = []
            while i < len(lines) and lines[i].startswith('|'):
                cells = [c.strip() for c in lines[i].strip('|').split('|')]
                if not all(set(c) <= set('-: ') for c in cells):
                    rows.append([Paragraph(inline(c), styles['cell']) for c in cells])
                i += 1
            if not rows:
                raise SystemExit(f'USER_MANUAL.md line {first}: a table with no rows (only separator lines)')
            n = len(rows[0])
            widths = [35 * mm, 135 * mm] if n == 2 else [170 * mm / n] * n
            table = Table(rows, colWidths=widths, repeatRows=1)
            table.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, 0), colors.HexColor('#dde4e8')), ('GRID', (0, 0), (-1, -1), 0.3, GREY),
                                       ('VALIGN', (0, 0), (-1, -1), 'TOP')]))
            flow += [table, Spacer(1, 3 * mm)]
            continue
        elif line.startswith('- '):
            flow.append(Paragraph(inline(line[2:]), styles['bullet'], bulletText='•'))
        elif line.strip():
            flow.append(Paragraph(inline(line), styles['tagline'] if cover else styles['body']))
            cover = False
        i += 1
    OUT.parent.mkdir(parents=True, exist_ok=True)
    doc = ManualDoc(str(OUT), pagesize=A4, leftMargin=20 * mm, rightMargin=20 * mm, topMargin=18 * mm, bottomMargin=18 * mm,
                            title=f"{PRODUCT} {VERSION} User Manual", author="OpenGrid")
    doc.multiBuild(flow, onFirstPage=footer, onLaterPages=footer)
    print(OUT)


def footer(canvas, doc):
    canvas.saveState()
    canvas.setFont('Helvetica', 8)
    canvas.setFillColor(GREY)
    canvas.drawString(20 * mm, 10 * mm, f"{PRODUCT} {VERSION} User Manual - OpenGrid")
    canvas.drawRightString(A4[0] - 20 * mm, 10 * mm, str(doc.page))
    canvas.restoreState()


if __name__ == '__main__':
    main()
