#!/usr/bin/env python3
"""Build the illustrated manual and actual-size labels from real controller screens.

Install tools/requirements-docs.txt in a virtual environment, then run this script.
The C++ screen capture runs on the host and never connects to the instrument.
"""
from pathlib import Path
import json
import os
import shutil
import subprocess

from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase.pdfmetrics import stringWidth
from reportlab.pdfgen import canvas
from reportlab.platypus import Paragraph, Table, TableStyle

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "print"
BUILD = ROOT / "build" / "user-docs"
INK = colors.HexColor("#182d32")
ACCENT = colors.HexColor("#236358")
MUTED = colors.HexColor("#526566")
PALE = colors.HexColor("#eff5f1")
LCD = colors.HexColor("#e0ead1")
MARGIN = 18 * mm
WIDTH, HEIGHT = A4
CONTENT = WIDTH - 2 * MARGIN


def screen_data():
    BUILD.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    core = ROOT / "lib" / "LightPulse" / "src"
    compiler = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
    if not compiler:
        raise SystemExit("A C++ compiler is required to capture the real LCD text.")
    executable = BUILD / "manual-screens"
    subprocess.run([compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", "-I", str(core),
                    *map(str, sorted(core.glob("*.cpp"))), str(ROOT / "tools" / "manual_screens.cpp"),
                    "-o", str(executable)], check=True)
    result = subprocess.run([str(executable)], text=True, capture_output=True, check=True)
    screens = {}
    for line in result.stdout.splitlines():
        name, first, second = line.split("\t")
        assert len(first) == len(second) == 16
        screens[name] = [first, second]
    (OUT / "lcd-screens.json").write_text(json.dumps(screens, indent=2) + "\n")
    return screens


def style(size=10.5, leading=15, color=INK, bold=False):
    return ParagraphStyle("body", fontName="Helvetica-Bold" if bold else "Helvetica",
                          fontSize=size, leading=leading, textColor=color, alignment=TA_LEFT)


class Manual:
    def __init__(self, screens):
        self.c = canvas.Canvas(str(OUT / "Light-Pulse-user-manual.pdf"), pagesize=A4, invariant=1)
        self.c.setTitle("Light Pulse | User manual")
        self.c.setAuthor("Light-Pulse_Shilo")
        self.screens = screens
        self.page_number = 0
        self.y = HEIGHT

    def page(self, title, subtitle):
        if self.page_number:
            self.footer()
            self.c.showPage()
        self.page_number += 1
        self.c.setFillColor(ACCENT)
        self.c.rect(MARGIN, HEIGHT - 21 * mm, 12 * mm, 2 * mm, fill=1, stroke=0)
        self.c.setFont("Helvetica-Bold", 9)
        self.c.drawString(MARGIN + 16 * mm, HEIGHT - 20.5 * mm, "LIGHT PULSE  /  USER MANUAL")
        self.c.setFillColor(INK)
        self.c.setFont("Helvetica-Bold", 25)
        self.c.drawString(MARGIN, HEIGHT - 36 * mm, title)
        self.y = HEIGHT - 42 * mm
        self.para(subtitle, size=10, color=MUTED, after=16)

    def reserve(self, height):
        if self.y - height < 19 * mm:
            raise RuntimeError(f"Page {self.page_number} overflows by {19 * mm - self.y + height:.1f} points")

    def para(self, text, size=10.5, color=INK, after=9):
        p = Paragraph(text, style(size, size * 1.4, color))
        _, h = p.wrap(CONTENT, HEIGHT)
        self.reserve(h + after)
        p.drawOn(self.c, MARGIN, self.y - h)
        self.y -= h + after

    def heading(self, text):
        self.reserve(28)
        self.c.setFillColor(ACCENT)
        self.c.setFont("Helvetica-Bold", 13)
        self.c.drawString(MARGIN, self.y - 13, text)
        self.y -= 24

    def note(self, title, text):
        p = Paragraph(f"<b>{title}</b><br/>{text}", style(10, 14))
        _, h = p.wrap(CONTENT - 24, HEIGHT)
        self.reserve(h + 25)
        self.c.setFillColor(PALE)
        self.c.roundRect(MARGIN, self.y - h - 16, CONTENT, h + 16, 5, fill=1, stroke=0)
        p.drawOn(self.c, MARGIN + 12, self.y - h - 8)
        self.y -= h + 25

    def screens_row(self, *items):
        gap = 12
        w = (CONTENT - gap * (len(items) - 1)) / len(items)
        caption_heights = []
        captions = []
        for key, caption in items:
            p = Paragraph(caption, style(9, 12, MUTED))
            _, h = p.wrap(w, HEIGHT)
            caption_heights.append(h)
            captions.append(p)
        height = 65 + max(caption_heights) + 13
        self.reserve(height)
        for i, ((key, _), p, h) in enumerate(zip(items, captions, caption_heights)):
            x = MARGIN + i * (w + gap)
            self.c.setFillColor(INK)
            self.c.roundRect(x, self.y - 58, w, 58, 5, fill=1, stroke=0)
            self.c.setFillColor(LCD)
            self.c.roundRect(x + 5, self.y - 53, w - 10, 48, 3, fill=1, stroke=0)
            self.c.setFillColor(INK)
            font_size = min(13, (w - 24) / (16 * 0.6))
            self.c.setFont("Courier-Bold", font_size)
            for j, line in enumerate(self.screens[key]):
                text_w = stringWidth(line, "Courier-Bold", font_size)
                self.c.drawString(x + (w - text_w) / 2, self.y - 22 - j * 18, line)
            p.drawOn(self.c, x, self.y - 65 - h)
        self.y -= height

    def table(self, rows, widths=None):
        widths = widths or [0.28, 0.72]
        cells = [[Paragraph(cell, style(9.5, 13, bold=(i == 0))) for cell in row]
                 for i, row in enumerate(rows)]
        t = Table(cells, colWidths=[CONTENT * f for f in widths])
        t.setStyle(TableStyle([
            ("VALIGN", (0, 0), (-1, -1), "TOP"),
            ("BACKGROUND", (0, 0), (-1, 0), PALE),
            ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#d5dfda")),
            ("TOPPADDING", (0, 0), (-1, -1), 7),
            ("BOTTOMPADDING", (0, 0), (-1, -1), 7),
            ("LEFTPADDING", (0, 0), (-1, -1), 8),
            ("RIGHTPADDING", (0, 0), (-1, -1), 8),
        ]))
        _, h = t.wrap(CONTENT, HEIGHT)
        self.reserve(h + 12)
        t.drawOn(self.c, MARGIN, self.y - h)
        self.y -= h + 12

    def footer(self):
        self.c.setStrokeColor(colors.HexColor("#d5dfda"))
        self.c.line(MARGIN, 16 * mm, WIDTH - MARGIN, 16 * mm)
        self.c.setFillColor(MUTED)
        self.c.setFont("Helvetica", 8)
        self.c.drawString(MARGIN, 11 * mm, "Light-Pulse_Shilo  |  26 November 2026  |  Continuous-countdown edition")
        self.c.drawRightString(WIDTH - MARGIN, 11 * mm, f"{self.page_number} / 8")

    def finish(self):
        assert self.page_number == 8
        self.footer()
        self.c.save()


def make_manual(screens):
    m = Manual(screens)
    m.page("Meet the two knobs", "A guide to steady illumination, pulse programs, and saved experiments.")
    m.note("Press left = BACK. Press right = OK.",
           "Turn the left knob to choose a menu item. Press the right knob to open it. Both knobs increase clockwise.")
    m.screens_row(("home", "The home screen at startup."), ("controls", "Home &gt; Controls gives an on-device reminder."))
    m.table([
        ["Where you are", "Turn / press"],
        ["In a menu", "Turn <b>left</b> to select. Press <b>right</b> to open. Press <b>left</b> to go back."],
        ["Editing a setting", "Turn <b>left</b> to choose the step size. Turn <b>right</b> to change the value. Press right to accept; left to cancel."],
        ["Steady light", "Turn <b>left</b> for red and <b>right</b> for white. The light changes immediately."],
        ["During a run", "Press <b>either knob</b> to stop and turn both channels off. Turning knobs does not change a running program."],
    ])
    m.heading("What the display means")
    m.para("<b>&gt;</b> marks the selected menu action. <b>*</b> marks a working program that needs an explicit save: use Save program to keep it. <b>LIVE</b> means the displayed intensity is being applied to the lamp.")
    m.para("A <b>click</b> in this guide means pressing a knob. A <b>detent</b> is one small step as you turn it. You never need to press both knobs together.")
    m.note("At power-up", "The output starts off. Load a saved program if you want to reuse it; the instrument does not automatically load or run the last experiment.")

    m.page("Steady light", "Use the two knobs as an immediate red / white dimmer.")
    m.para("<b>1. Open Steady light.</b> On Home, turn left until Steady light is selected, then press right.")
    m.screens_row(("home", "Press right to open."), ("steady", "Example: red 10%, white 5%."))
    m.para("<b>2. Adjust the light.</b> Turn left for red and right for white. Clockwise increases the level; counterclockwise decreases it. Each detent changes one percentage point. Watch the light change as you turn.")
    m.para("<b>3. Keep it on.</b> Press right to accept and return Home. The mixture stays on and the Home header says ON.")
    m.screens_row(("home_on", "ON confirms that steady illumination is being held."), ("home", "Press left from Steady or Home to switch off."))
    m.para("<b>4. Switch off.</b> Press left while in Steady light or Home. You can also choose All lights off from Home and press right.")
    m.heading("Returning to your settings")
    m.para("Reopening Steady light resumes the red and white values from this powered session. Setting both to zero is also an off setting. Turning the unit off resets the steady values to zero; they are not stored in the four program slots.")
    m.note("Changing modes", "Opening Pulse program, Load program, or Save program switches steady illumination off. Intensity editors inside a pulse program provide their own LIVE preview; leaving an editor ends that preview.")
    m.para("Percentages describe each channel's available control range. Red and white are independent and do not have to add up to 100%. They are not calibrated measurements of light at the sample.", size=10, color=MUTED)

    m.page("Build a pulse program", "Worked example: 10 red pulses, 100 ms each, with five-minute gaps and a white background.")
    m.para("<b>1. Home &gt; Pulse program.</b> Turn left to Pulse program, then press right. To edit any listed setting, select it with the left knob and press right. Change its value with the right knob, then press right to accept.")
    m.screens_row(("home_program", "Open the pulse program."), ("program", "Start is the first action; turn left to the settings below it."))
    m.para("<b>2. Set the shared background.</b> Choose Bg red and set 0%. Choose Bg white and set 10%. Each intensity editor previews the complete mixture while you adjust it.")
    m.screens_row(("background_red", "Background red: 0%."), ("background_white", "Background white: 10%."))
    m.para("<b>3. Choose one block and its end state.</b> Set Blocks to 1. Set End to Lights off if you want darkness after the final pulse. The initial end choice is Background, so check this deliberately.")
    m.para("<b>4. Open Edit block 1.</b> Set Red to 25% and White to 10%. These are the levels <b>during</b> a pulse. Keeping white at 10% in both background and pulse keeps its commanded level constant.")
    m.screens_row(("end_off", "Choose the final end state."), ("edit_block", "Open the block's settings."), ("pulse_red", "Accept Red, then edit White."))
    m.note("Pulse levels are absolute", "They replace the background during the pulse; they are not added to it. A background of red 0%, white 0% gives dark gaps. Press left in an editor to discard that draft change.")

    m.page("Set times and pulse count", "Continue inside Edit block 1. Each setting has a value and an adjustment step.")
    m.para("<b>5. Set On to 100 ms.</b> Select On and press right. Turn left to choose the needed step, then right to reach 100ms. Press right to accept. On is the duration of each pulse.")
    m.screens_row(("pulse_time", "10 ms is the fine step for a short pulse."), ("gap_seconds", "Gap initially opens with a seconds step."))
    m.para("<b>6. Set Gap to five minutes.</b> Open Gap. Turn left clockwise until the header says <b>Gap step 1m</b>. Turn right slowly until the value is <b>5m00.00s</b>, then press right. From the initial two-second gap: two left detents select minutes, then five slow right detents reach five minutes.")
    m.screens_row(("gap_minute_step", "Selecting a step alone leaves the value unchanged."), ("gap_five_minutes", "The first minute increment lands on exactly one minute."))
    m.para("<b>7. Set Pulses to 10.</b> Open Pulses, adjust the count, and press right. The menu now highlights Start program. You can start from here, or go back Home and save first.")
    m.screens_row(("pulse_count", "Slow turns adjust one pulse at a time."), ("block_start", "Confirming the count highlights Start program."))
    m.note("Cover a large range without endless turning", "Spin right quickly for larger time/count jumps; pause or reverse for precision. Turn left to choose a fixed step: time 10ms / 100ms / 1s / 10s / 1m; count 1 / 10 / 100; intensity 1% / 10%. Time changes land on that step's grid. Presses always accept or cancel, never change the scale.")

    m.page("Start and read the countdown", "The countdown stays visible throughout each pulse and each gap.")
    m.para("<b>1. Select Start program.</b> It is at the top of Pulse program and the bottom of every block. Press right to open review. Turn left to switch between total pulse count and total duration.")
    m.screens_row(("review", "Example: one block, ten pulses."), ("duration", "Example duration: 45 minutes, 1 second."))
    m.para("<b>2. Press right on Start now.</b> The first pulse begins immediately. Start always runs the complete program from block 1, even if you opened it from a later block.")
    m.screens_row(("running_pulse", "PULSE: time remaining in this pulse."), ("running_gap", "GAP: time remaining until the next pulse."))
    m.para("<b>B1/1</b> means block 1 of 1. <b>P1/10</b> means pulse 1 of 10 in that block. During its following gap, the pulse number stays at 1 until pulse 2 starts. The countdown is for the current phase, not the entire experiment.")
    m.para("<b>3. Stop whenever needed.</b> Press either knob to stop, command both channels off, and return Home. There is no pause/resume; starting again begins at block 1. The display no longer alternates to a Stop prompt.")
    m.screens_row(("done_off", "End = Lights off."), ("done_background", "End = Background keeps that mixture on."))
    m.para("After the final pulse there is no extra gap. The chosen end state applies immediately. Press either knob at the completion screen to turn off and return Home. Settings cannot be edited or saved while running.")
    m.para("The screen refreshes about ten times a second, so a very short pulse may appear only briefly. Display updates are not a measurement of optical pulse accuracy.", size=10, color=MUTED)

    m.page("Save and load programs", "Four EEPROM slots retain programs when power is removed.")
    m.note("Editing is not automatic saving", "Pressing OK accepts a setting in the current working program. To retain it after power-off, use Save program and confirm a slot. Wait for Program saved before removing power. Running a program does not save it.")
    m.para("<b>Save:</b> Press left until Home. Select <b>Save program</b> and press right. Turn left to choose Slot 1, 2, 3, or 4; press right. At <b>Overwrite slot N</b>, press right to save, or left to cancel. An existing program in that slot is replaced.")
    m.screens_row(("save_slot", "Choose the storage slot."), ("save_confirm", "Press right to confirm this slot."), ("saved", "The save is complete. Press right for Home."))
    m.para("<b>Load:</b> From Home, select <b>Load program</b> and press right. Choose the slot with the left knob and press right. At <b>Replace program?</b>, press right to load, or left to cancel. Loading replaces any unsaved working edits.")
    m.screens_row(("load_slot", "Choose a saved slot."), ("load_confirm", "Confirm replacement of the working program."), ("loaded", "Loaded program: no unsaved-change asterisk."))
    m.table([
        ["Stored in each slot", "Not stored by Save program"],
        ["Background red/white; block count; every block's pulse red/white, On, Gap, and Pulses; final end state.",
         "Steady-light settings; current run position or elapsed time; an automatic restart or last-used slot selection."],
    ], [0.5, 0.5])
    m.para("<b>After a power cycle:</b> the lamp starts off and the working program starts at its defaults. Load your chosen slot, review it, then select Start program &gt; Start now. Slots use numbers rather than names; keep a note of which experiment is in each slot.")
    m.para("The <b>*</b> marks a program needing an explicit save. Accepting an editor marks it again, even if the value stayed the same. Save or Load clears the mark. Saved slots survive this firmware update; the update does not write EEPROM.", size=10, color=MUTED)

    m.page("Run several blocks in order", "Use up to four blocks for successive sets of pulses at different intensities or timings.")
    m.para("<b>1.</b> Open Pulse program &gt; Blocks. Set the count to 2, 3, or 4 and press right. The program menu gains Edit block 2, Edit block 3, and Edit block 4 as needed.")
    m.screens_row(("blocks_two", "Two active blocks."), ("edit_block_two", "Each block has its own settings."))
    m.para("<b>2.</b> Open each active block and set Red, White, On, Gap, and Pulses. Check every field; newly enabled blocks may contain defaults or previous working values. The background and final end state are shared across the program.")
    m.table([
        ["Example", "Block 1", "Block 2"],
        ["Pulse red / white", "25% / 10%", "50% / 10%"],
        ["On", "100 ms", "1 second"],
        ["Gap", "2 seconds", "5 seconds"],
        ["Pulses", "3", "2"],
    ], [0.38, 0.31, 0.31])
    m.para("<b>3.</b> Set background red 0%, white 10%; choose End: lights off. Select Start program, review, and press right on Start now. For this example the total is five pulses and 13.3 seconds; review rounds duration up to 14 seconds.")
    m.screens_row(("multi_review", "Pulse totals cover all active blocks."), ("multi_duration", "The review duration is rounded up to whole seconds."))
    m.note("How blocks join", "All repeats in block 1 run first, then block 2, and so on. The final pulse of a block is followed by that block's gap before the next block starts. There is no gap after the last pulse of the last block. Gap = 0 joins pulses without a background interval.")
    m.para("The program does not loop the whole block sequence. Each block's Pulses count controls its own repeats. Save program stores the complete sequence in one slot.")

    m.page("Reference and quick fixes", "Keep the small control label beside the instrument; use this page when a display needs explanation.")
    m.table([
        ["Setting", "Available range"],
        ["Red / White", "0-100% independently, for steady light, background, and each pulse block."],
        ["On / Gap", "On: 10 ms to 60 minutes. Gap: 0, or 10 ms to 60 minutes."],
        ["Pulses / Blocks", "1-9,999 pulses per block; 1-4 blocks per program."],
        ["Time labels", "ms = milliseconds; s = seconds; m = minutes. 5m00.00s means exactly five minutes."],
    ])
    m.heading("If something looks unexpected")
    m.para("<b>The light comes on while editing.</b> Intensity editors intentionally show LIVE previews. Accept or cancel to end the preview. Time/count editors do not illuminate the lamp.")
    m.para("<b>The light remains on after the run.</b> End is set to Background. Press either knob to switch off. Choose End: lights off for future runs, and save again if you want to retain that choice.")
    m.para("<b>Values disappeared after power-off.</b> Load the saved slot. Working edits and steady settings are not automatically saved. If you never confirmed Save program, the previous working values cannot be recovered from a slot.")
    m.screens_row(("empty_slot", "Empty/bad slot: no valid saved program in that slot."), ("timing_fault", "Timing fault: the run stopped and output was commanded off."))
    m.para("<b>Empty/bad slot or Save failed:</b> return Home and check the slot. A failed load leaves the working program intact. Do not assume a save succeeded without Program saved. If saving continues to fail, have the unit checked.")
    m.para("<b>Timing fault OFF:</b> acknowledge with either knob. The sequence was interrupted by a scheduling delay; it did not complete normally. Check the instrument before repeating the experiment.")
    m.note("Home menu", "Steady light &bull; Pulse program &bull; Load program &bull; Save program &bull; All lights off &bull; Controls. Turn left to choose, right press to open, left press to go back.")
    m.para("Intensity settings are not calibrated photon flux. White 100% preserves the original instrument's available white range (about 39% PWM duty); red and white percentages cannot be compared as equal optical power. Use a separate measurement when the experiment requires calibrated intensity or pulse timing.", size=9, color=MUTED)
    m.finish()


LABEL_W, LABEL_H = 106 * mm, 46 * mm


def draw_label(c, x, y):
    c.saveState()
    c.translate(x, y)
    c.setStrokeColor(colors.black)
    c.setLineWidth(0.5)
    c.roundRect(0.4, 0.4, LABEL_W - 0.8, LABEL_H - 0.8, 4, fill=0, stroke=1)
    c.setFillColor(colors.black)
    left, right = 3 * mm, 55 * mm
    c.setFont("Helvetica-Bold", 10)
    c.drawString(left, LABEL_H - 14, "LIGHT PULSE  /  QUICK GUIDE")
    c.setFont("Helvetica-Bold", 8.5)
    c.drawString(left, LABEL_H - 29, "LEFT press: BACK")
    c.drawString(right, LABEL_H - 29, "RIGHT press: OK")
    c.setLineWidth(0.4)
    c.line(left, LABEL_H - 37, LABEL_W - left, LABEL_H - 37)
    columns = [
        (left, "TURN THE KNOBS", ["Menu: left selects.", "Edit: left = step; right = value.",
                                 "Steady: left = red; right = white.", "Clockwise = increase.", "Back in Steady / Home = off."]),
        (right, "RUN / KEEP A PROGRAM", ["Start program > Start now.", "Either press during run: STOP / OFF.",
                                       "Save program > Slot > confirm.", "4 saved slots; no automatic saving.", "After power-up: Load program."]),
    ]
    for x_col, title, lines in columns:
        c.setFont("Helvetica-Bold", 7.2)
        c.drawString(x_col, LABEL_H - 49, title)
        c.setFont("Helvetica", 7.3)
        for i, line in enumerate(lines):
            max_w = (right - left - 5) if x_col == left else LABEL_W - right - left
            if stringWidth(line, "Helvetica", 7.3) > max_w:
                raise RuntimeError(f"Label text overflows: {line}")
            c.drawString(x_col, LABEL_H - 61 - i * 10.4, line)
    c.setFont("Helvetica-Oblique", 7.1)
    c.drawString(left, 11, "Fast right turns = larger time / count changes. Slow down to fine-tune.")
    c.restoreState()


def make_labels():
    c = canvas.Canvas(str(OUT / "Light-Pulse-side-label-106x46mm.pdf"), pagesize=(LABEL_W, LABEL_H), invariant=1)
    c.setTitle("Light Pulse side label | 106 x 46 mm")
    draw_label(c, 0, 0)
    c.showPage()
    c.save()

    c = canvas.Canvas(str(OUT / "Light-Pulse-side-label-A4.pdf"), pagesize=A4, invariant=1)
    c.setTitle("Light Pulse side label | A4 print sheet, actual size")
    c.setFont("Helvetica-Bold", 20)
    c.drawString(20 * mm, HEIGHT - 28 * mm, "Device-side quick guide")
    c.setFont("Helvetica", 11)
    for i, line in enumerate([
        "Print at 100% / Actual size. Turn off Fit to page or Shrink.",
        "Cut at the corner marks: the label is 106 x 46 mm.",
        "It fits inside a 110 x 50 mm area. Tape or glue it beside the controls.",
    ]):
        c.drawString(20 * mm, HEIGHT - (39 + i * 6) * mm, line)
    x, y = (WIDTH - LABEL_W) / 2, HEIGHT - 119 * mm
    draw_label(c, x, y)
    c.setLineWidth(0.5)
    for cx, cy, sx, sy in [(x, y, -1, -1), (x + LABEL_W, y, 1, -1),
                          (x, y + LABEL_H, -1, 1), (x + LABEL_W, y + LABEL_H, 1, 1)]:
        c.line(cx + sx * 2 * mm, cy, cx + sx * 5 * mm, cy)
        c.line(cx, cy + sy * 2 * mm, cx, cy + sy * 5 * mm)
    c.setFont("Helvetica-Bold", 10)
    c.drawString(x, y - 18 * mm, "Scale check: this line must measure 50 mm")
    ruler_y = y - 25 * mm
    c.line(x, ruler_y, x + 50 * mm, ruler_y)
    for tick in range(0, 51, 10):
        c.line(x + tick * mm, ruler_y - 2 * mm, x + tick * mm, ruler_y + 2 * mm)
    c.setFont("Helvetica", 9)
    c.drawString(x, ruler_y - 9 * mm, "Measure after printing before cutting out the label.")
    c.showPage()
    c.save()


if __name__ == "__main__":
    data = screen_data()
    make_manual(data)
    make_labels()
    print(f"Generated {len(data)} firmware screen captures, an 8-page manual, and two label PDFs in {OUT}")
