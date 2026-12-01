#!/usr/bin/env python3
"""Generate a 10-slide minimal SRS PPTX matching the RTU Parking Management System design."""

from pathlib import Path
from pptx import Presentation
from pptx.dml.color import RGBColor
from pptx.enum.shapes import MSO_SHAPE
from pptx.enum.text import MSO_ANCHOR, PP_ALIGN
from pptx.util import Inches, Pt

# Palette matching the reference RTU SRS minimal style
NAVY = RGBColor(0x19, 0x2D, 0x4A)
NAVY_MID = RGBColor(0x28, 0x41, 0x5E)
BLUE_DARK = RGBColor(0x2F, 0x65, 0xA4)
BLUE_SOFT = RGBColor(0xEB, 0xF3, 0xF9)
BLUE_PALE = RGBColor(0xD2, 0xE2, 0xF0)
BLUE_LIGHT_TEXT = RGBColor(0xBE, 0xD7, 0xEB)
TEAL = RGBColor(0x23, 0x91, 0x91)
GREEN_DARK = RGBColor(0x43, 0x91, 0x66)
GREEN_SOFT = RGBColor(0xEB, 0xF7, 0xEF)
RED_DARK = RGBColor(0xBC, 0x4C, 0x4C)
RED_SOFT = RGBColor(0xFC, 0xEF, 0xEF)
AMBER_DARK = RGBColor(0xDD, 0x91, 0x39)
AMBER_SOFT = RGBColor(0xFF, 0xF6, 0xE7)
GRAY_SOFT = RGBColor(0xF7, 0xF9, 0xFB)
GRAY_TEXT = RGBColor(0x69, 0x74, 0x80)
WHITE = RGBColor(0xFF, 0xFF, 0xFF)

FONT_NAME = "Arial"


def add_rect(
    slide,
    left: float,
    top: float,
    width: float,
    height: float,
    fill_color: RGBColor,
    border_color: RGBColor | None = None,
    border_pt: float = 1.5,
    rounded: bool = True,
):
    shape_type = MSO_SHAPE.ROUNDED_RECTANGLE if rounded else MSO_SHAPE.RECTANGLE
    shape = slide.shapes.add_shape(
        shape_type, Inches(left), Inches(top), Inches(width), Inches(height)
    )
    if rounded:
        shape.adjustments[0] = 0.14
    shape.fill.solid()
    shape.fill.fore_color.rgb = fill_color
    if border_color is not None:
        shape.line.color.rgb = border_color
        shape.line.width = Pt(border_pt)
    else:
        shape.line.fill.background()
    return shape


def set_shape_lines(
    shape,
    lines: list[tuple[str, int, bool, RGBColor]],
    align=PP_ALIGN.CENTER,
    valign=MSO_ANCHOR.MIDDLE,
    margin_lr: float = 0.08,
    margin_tb: float = 0.05,
):
    tf = shape.text_frame
    tf.word_wrap = True
    tf.vertical_anchor = valign
    tf.margin_left = Inches(margin_lr)
    tf.margin_right = Inches(margin_lr)
    tf.margin_top = Inches(margin_tb)
    tf.margin_bottom = Inches(margin_tb)

    for idx, (text, size_pt, bold, color) in enumerate(lines):
        p = tf.paragraphs[0] if idx == 0 else tf.add_paragraph()
        p.alignment = align
        p.space_after = Pt(2) if idx < len(lines) - 1 else Pt(0)
        run = p.add_run()
        run.text = text
        run.font.name = FONT_NAME
        run.font.size = Pt(size_pt)
        run.font.bold = bold
        run.font.color.rgb = color


def add_textbox(
    slide,
    left: float,
    top: float,
    width: float,
    height: float,
    text: str,
    size_pt: int,
    color: RGBColor,
    bold: bool = False,
    align=PP_ALIGN.LEFT,
):
    tb = slide.shapes.add_textbox(Inches(left), Inches(top), Inches(width), Inches(height))
    tf = tb.text_frame
    tf.word_wrap = True
    tf.margin_left = Inches(0)
    tf.margin_right = Inches(0)
    tf.margin_top = Inches(0)
    tf.margin_bottom = Inches(0)
    p = tf.paragraphs[0]
    p.alignment = align
    run = p.add_run()
    run.text = text
    run.font.name = FONT_NAME
    run.font.size = Pt(size_pt)
    run.font.bold = bold
    run.font.color.rgb = color
    return tb


def add_connector(
    slide, x1: float, y1: float, x2: float, y2: float, color: RGBColor = TEAL, width_pt: float = 1.75
):
    conn = slide.shapes.add_connector(
        1, Inches(x1), Inches(y1), Inches(x2), Inches(y2)
    )  # 1 = MSO_CONNECTOR.STRAIGHT
    conn.line.color.rgb = color
    conn.line.width = Pt(width_pt)
    return conn


def init_content_slide(prs: Presentation, title: str, page_num: int, total: int = 10):
    slide = prs.slides.add_slide(prs.slide_layouts[6])
    bg = slide.background.fill
    bg.solid()
    bg.fore_color.rgb = WHITE

    # Top teal accent strip
    add_rect(slide, 0.0, 0.0, 13.33, 0.14, TEAL, rounded=False)
    add_textbox(slide, 0.55, 0.32, 12.20, 0.55, title, 25, NAVY, bold=True)
    add_textbox(
        slide,
        0.55,
        7.10,
        9.00,
        0.22,
        "RTU  •  PARKING MANAGEMENT SYSTEM  •  C++ DSA",
        8.5,
        GRAY_TEXT,
        bold=False,
    )
    add_textbox(
        slide,
        11.20,
        7.10,
        1.55,
        0.22,
        f"{page_num}/{total}",
        8.5,
        GRAY_TEXT,
        bold=False,
        align=PP_ALIGN.RIGHT,
    )
    return slide


def build_presentation(output_path: Path):
    prs = Presentation()
    prs.slide_width = Inches(13.33)
    prs.slide_height = Inches(7.50)

    # ---------------- Slide 1: Cover ----------------
    s1 = prs.slides.add_slide(prs.slide_layouts[6])
    s1.background.fill.solid()
    s1.background.fill.fore_color.rgb = NAVY

    banner = add_rect(s1, 0.85, 0.95, 11.63, 1.25, BLUE_DARK, TEAL, border_pt=2.0)
    set_shape_lines(banner, [("PARKING MANAGEMENT SYSTEM", 30, True, WHITE)])

    add_textbox(
        s1,
        1.10,
        2.42,
        11.13,
        0.55,
        "Software Requirements Specification (SRS)",
        22,
        BLUE_PALE,
        bold=False,
        align=PP_ALIGN.CENTER,
    )

    pillars = ["LINKED LIST", "QUEUE", "STACK", "SEARCHING", "SORTING"]
    pill_w = 2.05
    gap = 0.28
    start_x = (13.33 - (len(pillars) * pill_w + (len(pillars) - 1) * gap)) / 2
    for i, label in enumerate(pillars):
        pill = add_rect(s1, start_x + i * (pill_w + gap), 3.60, pill_w, 0.68, NAVY_MID, TEAL, 1.5)
        set_shape_lines(pill, [(label, 14, True, WHITE)])

    add_textbox(
        s1,
        1.00,
        5.25,
        11.33,
        0.55,
        "Student: ____________________     Roll No.: ____________________",
        15,
        WHITE,
        align=PP_ALIGN.CENTER,
    )
    add_textbox(
        s1,
        1.00,
        6.62,
        11.33,
        0.35,
        "RTU  •  Academic Project (C++ DSA)",
        11,
        BLUE_LIGHT_TEXT,
        align=PP_ALIGN.CENTER,
    )

    # ---------------- Slide 2: Problem -> Solution ----------------
    s2 = init_content_slide(prs, "1. Problem → Solution", 2)

    c_prob = add_rect(s2, 0.70, 1.65, 3.15, 1.35, RED_SOFT, RED_DARK)
    set_shape_lines(
        c_prob,
        [("MANUAL PARKING", 17, True, RED_DARK), ("Slow records • Errors", 14, False, NAVY)],
    )
    add_connector(s2, 3.95, 2.32, 5.05, 2.32, TEAL)

    c_sys = add_rect(s2, 5.15, 1.65, 3.00, 1.35, BLUE_SOFT, BLUE_DARK)
    set_shape_lines(
        c_sys,
        [("PARKING SYSTEM", 17, True, BLUE_DARK), ("C++ DSA Engine", 14, False, NAVY)],
    )
    add_connector(s2, 8.25, 2.32, 9.35, 2.32, TEAL)

    c_res = add_rect(s2, 9.45, 1.65, 3.15, 1.35, GREEN_SOFT, GREEN_DARK)
    set_shape_lines(
        c_res,
        [("RESULT", 17, True, GREEN_DARK), ("Clear slot status", 14, False, NAVY)],
    )

    add_textbox(s2, 0.90, 4.15, 11.50, 0.55, "Main functions", 20, NAVY, bold=True, align=PP_ALIGN.CENTER)
    funcs = ["Entry", "Slot\nAllocation", "Waiting\nQueue", "Exit & Fee", "Search &\nSort"]
    for i, f in enumerate(funcs):
        fx = 0.90 + i * 2.45
        box = add_rect(s2, fx, 5.00, 1.85, 0.95, GRAY_SOFT, BLUE_DARK)
        lines = [(part, 14, True, NAVY) for part in f.split("\n")]
        set_shape_lines(box, lines)

    # ---------------- Slide 3: Users & Main Functions ----------------
    s3 = init_content_slide(prs, "2. Users & Main Functions", 3)

    actors = [("DRIVER", 1.95), ("ATTENDANT", 3.55), ("ADMIN", 5.15)]
    for name, ay in actors:
        a = add_rect(s3, 0.80, ay, 2.30, 0.95, BLUE_SOFT, BLUE_DARK)
        set_shape_lines(a, [(name, 16, True, NAVY)])
        add_connector(s3, 3.10, ay + 0.475, 4.95, ay + 0.475, TEAL)

    hub = add_rect(s3, 4.95, 1.65, 3.30, 4.80, BLUE_DARK, TEAL, 2.0)
    set_shape_lines(
        hub,
        [("PARKING", 20, True, WHITE), ("MANAGEMENT", 20, True, WHITE), ("SYSTEM", 20, True, WHITE)],
    )

    right_funcs = [
        ("View slot / search / fee", 1.75),
        ("Entry, queue & exit", 2.85),
        ("Manage slots (Linked List)", 3.95),
        ("Sorted reports & stack log", 5.05),
    ]
    for label, ry in right_funcs:
        add_connector(s3, 8.25, ry + 0.375, 9.15, ry + 0.375, TEAL)
        rf = add_rect(s3, 9.15, ry, 3.35, 0.75, GREEN_SOFT, GREEN_DARK)
        set_shape_lines(rf, [(label, 14, True, NAVY)])

    # ---------------- Slide 4: Vehicle Entry & Exit Workflow ----------------
    s4 = init_content_slide(prs, "3. Vehicle Entry & Exit Workflow", 4)

    steps = [
        ("1", "Enter\nvehicle", BLUE_SOFT, BLUE_DARK),
        ("2", "Check\nduplicate", BLUE_SOFT, BLUE_DARK),
        ("3", "Find slot /\nQueue", BLUE_SOFT, BLUE_DARK),
        ("4", "Park & push\nStack", BLUE_SOFT, BLUE_DARK),
        ("5", "Exit, Search\n& Fee", GREEN_SOFT, GREEN_DARK),
        ("6", "Free / Assign\nQueue", GREEN_SOFT, GREEN_DARK),
    ]
    for i, (num, desc, fill_c, brd_c) in enumerate(steps):
        sx = 0.48 + i * 2.12
        box = add_rect(s4, sx, 2.45, 1.80, 1.35, fill_c, brd_c)
        lines = [(num, 16, True, NAVY)] + [(ln, 13, True, NAVY) for ln in desc.split("\n")]
        set_shape_lines(box, lines)
        if i < len(steps) - 1:
            add_connector(s4, sx + 1.82, 3.12, sx + 2.10, 3.12, TEAL)

    rule = add_rect(s4, 1.35, 5.05, 10.63, 0.78, GRAY_SOFT, BLUE_DARK)
    set_shape_lines(
        rule,
        [("Rule: one active session per vehicle  •  one vehicle per occupied slot", 16, True, NAVY)],
    )

    # ---------------- Slide 5: DSA 1 — Linked List ----------------
    s5 = init_content_slide(prs, "4. DSA 1 — Linked List for Parking Slots", 5)
    add_textbox(
        s5,
        0.75,
        1.18,
        11.83,
        0.45,
        "Singly Linked List stores dynamic parking slot nodes and completed session records.",
        16,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    slot_nodes = [
        ("S-01", "FREE (2W)", GREEN_SOFT, GREEN_DARK),
        ("S-02", "OCCUPIED", BLUE_SOFT, BLUE_DARK),
        ("S-03", "FREE (4W)", GREEN_SOFT, GREEN_DARK),
        ("S-04", "UNAVAILABLE", RED_SOFT, RED_DARK),
        ("S-05", "FREE (4W)", GREEN_SOFT, GREEN_DARK),
    ]
    for i, (sid, st, fc, bc) in enumerate(slot_nodes):
        nx = 0.55 + i * 2.38
        node = add_rect(s5, nx, 2.65, 2.02, 1.35, fc, bc)
        set_shape_lines(node, [(sid, 16, True, bc), (st, 14, True, bc)])
        if i < len(slot_nodes) - 1:
            add_connector(s5, nx + 2.04, 3.32, nx + 2.36, 3.32, GRAY_TEXT)

    add_textbox(s5, 12.25, 3.15, 0.85, 0.35, "→ NULL", 13, GRAY_TEXT, bold=True)

    use5 = add_rect(s5, 1.45, 5.15, 10.43, 0.90, GRAY_SOFT, BLUE_DARK)
    set_shape_lines(
        use5,
        [("Use: dynamic add / remove slots  •  scan compatible free slot  •  O(n) traversal", 16, True, NAVY)],
    )

    # ---------------- Slide 6: DSA 2 — Queue ----------------
    s6 = init_content_slide(prs, "5. DSA 2 — Queue for Waiting Vehicles", 6)
    add_textbox(
        s6,
        0.75,
        1.18,
        11.83,
        0.45,
        "FIFO Queue holds arriving vehicles when all compatible slots are occupied.",
        16,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    q_items = [
        ("REAR (Enqueue)", "RJ14KL6006", AMBER_SOFT, AMBER_DARK),
        ("WAITING #2", "RJ14IJ5005", BLUE_SOFT, BLUE_DARK),
        ("FRONT (Next)", "RJ14GH4004", BLUE_SOFT, BLUE_DARK),
        ("EXIT TO SLOT", "Assign S-04", GREEN_SOFT, GREEN_DARK),
    ]
    for i, (tag, val, fc, bc) in enumerate(q_items):
        qx = 0.85 + i * 3.00
        box = add_rect(s6, qx, 2.55, 2.55, 1.20, fc, bc)
        set_shape_lines(box, [(tag, 13, True, bc), (val, 15, True, NAVY)])
        if i < len(q_items) - 1:
            add_connector(s6, qx + 2.57, 3.15, qx + 2.98, 3.15, TEAL)

    use6 = add_rect(s6, 1.85, 4.75, 9.63, 0.90, GRAY_SOFT, BLUE_DARK)
    set_shape_lines(
        use6,
        [("Separate 2W & 4W FIFO waiting lanes auto-promote on vehicle exit", 16, True, NAVY)],
    )
    add_textbox(
        s6,
        1.50,
        5.98,
        10.33,
        0.35,
        "Queue supports O(1) insertion at rear and O(1) removal from front.",
        14,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    # ---------------- Slide 7: DSA 3 — Stack ----------------
    s7 = init_content_slide(prs, "6. DSA 3 — Stack for Recent History & Undo", 7)
    add_textbox(
        s7,
        0.75,
        1.18,
        11.83,
        0.45,
        "LIFO Stack stores recent actions with the newest event on TOP for log view and Undo.",
        16,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    stack_layers = [
        ("TOP  →  ENTRY  •  RJ14AB1234  (Slot S-04)", AMBER_SOFT, AMBER_DARK, NAVY),
        ("SLOT_ASSIGNED  •  RJ14GH4004  (From Queue)", BLUE_SOFT, BLUE_DARK, NAVY),
        ("EXIT & FEE  •  RJ14EF9012  (Rs 60 Paid)", GREEN_SOFT, GREEN_DARK, NAVY),
        ("ADMIN  •  Slot S-07 Added (2W)", GRAY_SOFT, GRAY_TEXT, NAVY),
    ]
    for i, (txt, fc, bc, tc) in enumerate(stack_layers):
        box = add_rect(s7, 2.55, 1.88 + i * 0.88, 8.23, 0.72, fc, bc)
        set_shape_lines(box, [(txt, 14, i == 0, tc)])

    use7 = add_rect(s7, 1.95, 5.65, 9.43, 0.80, GRAY_SOFT, BLUE_DARK)
    set_shape_lines(
        use7,
        [("O(1) push, peek & pop  •  Supports Undo Last Entry safely", 16, True, NAVY)],
    )

    # ---------------- Slide 8: DSA 4 — Searching & Sorting ----------------
    s8 = init_content_slide(prs, "7. DSA 4 — Searching & Sorting", 8)
    add_textbox(
        s8,
        0.75,
        1.18,
        11.83,
        0.45,
        "Custom C++ searching and sorting algorithms power fast lookup and ordered reports.",
        16,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    # Left Card: Searching
    s_hdr = add_rect(s8, 0.85, 1.90, 5.55, 0.65, NAVY, TEAL)
    set_shape_lines(s_hdr, [("SEARCHING", 16, True, WHITE)])

    s_b = add_rect(s8, 0.85, 2.75, 5.55, 1.05, BLUE_SOFT, BLUE_DARK)
    set_shape_lines(
        s_b,
        [("Binary Search  —  O(log n)", 15, True, BLUE_DARK), ("Lookup active vehicle by plate / session ID", 13, False, NAVY)],
    )
    s_l = add_rect(s8, 0.85, 4.00, 5.55, 1.05, GREEN_SOFT, GREEN_DARK)
    set_shape_lines(
        s_l,
        [("Linear Search  —  O(n)", 15, True, GREEN_DARK), ("Scan linked slots, waiting queue & past visits", 13, False, NAVY)],
    )

    # Right Card: Sorting
    so_hdr = add_rect(s8, 6.93, 1.90, 5.55, 0.65, NAVY, TEAL)
    set_shape_lines(so_hdr, [("SORTING", 16, True, WHITE)])

    so_q = add_rect(s8, 6.93, 2.75, 5.55, 1.05, AMBER_SOFT, AMBER_DARK)
    set_shape_lines(
        so_q,
        [("Quick Sort  —  O(n log n) avg", 15, True, AMBER_DARK), ("Sort active vehicles by Plate, Time, or Slot ID", 13, False, NAVY)],
    )
    so_m = add_rect(s8, 6.93, 4.00, 5.55, 1.05, BLUE_SOFT, BLUE_DARK)
    set_shape_lines(
        so_m,
        [("Merge Sort  —  O(n log n)", 15, True, BLUE_DARK), ("Sort billing receipts & Linked Lists in-place", 13, False, NAVY)],
    )

    foot8 = add_rect(s8, 1.65, 5.45, 10.03, 0.85, GRAY_SOFT, BLUE_DARK)
    set_shape_lines(
        foot8,
        [("Implemented manually from scratch with comparison & move counters", 15, True, NAVY)],
    )

    # ---------------- Slide 9: System Architecture ----------------
    s9 = init_content_slide(prs, "8. System Architecture", 9)

    layers = [
        ("USER INTERFACE", "Qt6 Desktop GUI & Menu-Driven C++ CLI  (Driver • Attendant • Admin)", BLUE_SOFT, BLUE_DARK),
        ("APPLICATION LOGIC", "Entry • Queue Promotion • Exit • Fee • Undo • Validation", GRAY_SOFT, BLUE_DARK),
        ("DSA LAYER", "Linked List • FIFO Queue • LIFO Stack • Searching • Sorting", GREEN_SOFT, GREEN_DARK),
        ("STORAGE (OPTIONAL)", "Local text file persistence (parking_data.txt)", AMBER_SOFT, AMBER_DARK),
    ]
    for i, (title, sub, fc, bc) in enumerate(layers):
        ly = 1.35 + i * 1.32
        box = add_rect(s9, 2.15, ly, 9.03, 0.90, fc, bc)
        set_shape_lines(box, [(title, 15, True, NAVY), (sub, 13.5, False, NAVY)])
        if i < len(layers) - 1:
            add_connector(s9, 6.66, ly + 0.91, 6.66, ly + 1.30, TEAL)

    # ---------------- Slide 10: Testing & Conclusion ----------------
    s10 = init_content_slide(prs, "9. Testing & Conclusion", 10)

    tests = [
        ("Free slot", "Allocate & push Stack", 0.70, 1.35),
        ("Full lot", "Enqueue in FIFO Queue", 6.90, 1.35),
        ("Duplicate vehicle", "Reject active / queued", 0.70, 2.55),
        ("Valid exit", "Binary Search, Fee & Free", 6.90, 2.55),
        ("Undo last entry", "Pop Stack & restore slot", 0.70, 3.75),
        ("Sorted reports", "Quick & Merge Sort pass", 6.90, 3.75),
    ]
    for inp, exp, tx, ty in tests:
        b_in = add_rect(s10, tx, ty, 2.25, 0.82, BLUE_SOFT, BLUE_DARK)
        set_shape_lines(b_in, [(inp, 14, True, NAVY)])
        add_connector(s10, tx + 2.30, ty + 0.41, tx + 2.75, ty + 0.41, TEAL)
        b_out = add_rect(s10, tx + 2.80, ty, 2.90, 0.82, GREEN_SOFT, GREEN_DARK)
        set_shape_lines(b_out, [(exp, 14, True, GREEN_DARK)])

    summary = add_rect(s10, 0.85, 5.15, 11.63, 0.88, NAVY, TEAL, 2.0)
    set_shape_lines(
        summary,
        [("LINKED LIST = slots   •   QUEUE = waiting   •   STACK = history/undo   •   SEARCH & SORT = lookup/reports", 14, True, WHITE)],
    )
    add_textbox(
        s10,
        1.10,
        6.30,
        11.13,
        0.35,
        "Update student details on Slide 1; verified against C++20 implementation & automated tests.",
        12,
        GRAY_TEXT,
        align=PP_ALIGN.CENTER,
    )

    output_path.parent.mkdir(parents=True, exist_ok=True)
    prs.save(str(output_path))


if __name__ == "__main__":
    out = Path(__file__).resolve().parent / "RTU_Parking_SRS_10_Pages_DSA.pptx"
    build_presentation(out)
    print(f"Generated: {out}")
