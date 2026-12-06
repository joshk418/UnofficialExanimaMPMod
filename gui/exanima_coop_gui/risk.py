""

















import tkinter as tk
import tkinter.font as tkfont
from tkinter import ttk

from . import __version__
from . import about as AB
from . import notice as NT
from . import theme as T
from .theme import px
from .widgets import RoundButton, RoundFrame, round_rect

SETTINGS_KEY = "risk_ack"
WAIT_S = 10
PILL = "AI DISCLOSURE"
TITLE = "Built with the assistance of AI"
LEAD = ("This mod was built with the assistance of AI, under the developer's direction. The AI was the main coder; "
        "the developer, the main thinker. The AI had more free rein on the simpler, common parts; the novel solutions, "
        "the vision and the design are the developer's own. Every change is proven by the developer's own test "
        "frameworks before it ships.")
TILES = (
    ("On your PC",
     "Runs inside Exanima and connects only to your friends through Steam, plus an update check with GitHub you can "
     "turn off. No account, no analytics. Its files stay in %APPDATA%\\ExanimaCoop."),
    ("How it's checked",
     "Every release is scanned with Microsoft Defender and VirusTotal. The download holds only our own programs and "
     "standard Python files. Automated tests run before every release."),
    ("The risk",
     "Tested extensively, but not every line of code can be read and vetted by the developer, and that gap is a risk. "
     "The likely worst case is a crash, a glitch or a lost save, so keep backups. Anything beyond that is unlikely and "
     "was never the intent, but it can't be ruled out. If that's not OK for you, don't install it."),
)
POINTER = "The full notice is in the README and on the release page."
CONTINUE = "I understand, continue"
QUIT = "Quit"
DISCLAIMER = ("THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT "
              "LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO "
              "EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER "
              "IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR "
              "THE USE OR OTHER DEALINGS IN THE SOFTWARE.")
SEE_LICENCE = "See LICENSE.txt sections 9 and 10."


TILE_MIN_W = 110
TILE_GAP = 8
TILE_PAD = 8


def tile_columns(width, min_w, gap):
    ""
    return 3 if width - 2 * gap >= 3 * min_w else 1


def acknowledged(settings, version=__version__):
    ""
    return (settings or {}).get(SETTINGS_KEY) == version


def needs_warning(settings, version=__version__, bypass=False, force=False):
    ""

    if force:
        return True
    if bypass:
        return False
    return not acknowledged(settings, version)


def seed(settings, version=__version__):
    ""
    settings[SETTINGS_KEY] = version
    return settings


class RiskGate(tk.Frame):
    ""





    def __init__(self, parent, on_continue, on_quit, wait_s=None, on_short=None):
        super().__init__(parent, bg=T.BG)
        self.on_continue = on_continue
        self.on_quit = on_quit
        self.on_short = on_short
        self._shown = False
        self.left = WAIT_S if wait_s is None else wait_s
        self._after = None
        tk.Label(self, text=AB.PRODUCT_NAME, bg=T.BG, fg=T.ACCENT, font=(T.FONT_TITLE, 16, "bold"),
                 anchor="w").pack(side="top", fill="x")
        tk.Label(self, text="Please read before you go on.", bg=T.BG, fg=T.MUTED, font=T.font(9), anchor="w",
                 justify="left").pack(side="top", fill="x", pady=(px(2), px(8)))
        foot = tk.Frame(self, bg=T.BG)
        foot.pack(side="bottom", fill="x", pady=(px(10), 0))
        self.continue_btn = RoundButton(foot, NT.count_label(CONTINUE, self.left), self._continue, kind="primary",
                                        height=36, size=10)
        self.continue_btn.pack(side="right")
        self.quit_btn = RoundButton(foot, QUIT, self._quit, kind="secondary", height=36, size=10)
        self.quit_btn.pack(side="right", padx=(0, px(8)))
        card = RoundFrame(self, fill=T.NOTICE_CARD, outline=T.NOTICE_EDGE, pad=12, outline_width=2)
        card.pack(side="top", fill="both", expand=True)
        self.card = card
        gutter = tk.Frame(card.inner, bg=T.NOTICE_CARD, width=px(12))
        gutter.pack(side="right", fill="y")
        gutter.pack_propagate(False)
        self.bar = ttk.Scrollbar(gutter, orient="vertical", style="Dark.Vertical.TScrollbar")
        self.scrolls = False
        self.text = tk.Text(card.inner, bg=T.NOTICE_CARD, fg=T.NOTICE_LEAD, font=T.font(10), wrap="word", relief="flat",
                            bd=0, highlightthickness=0, padx=px(2), pady=px(2), cursor="arrow", width=1, height=1,
                            selectbackground=T.ACCENT_LO, selectforeground=T.ON_ACCENT, insertwidth=0, takefocus=0)
        self.bar.configure(command=self.text.yview)
        self.text.configure(yscrollcommand=self._scrolled)
        self.text.pack(side="left", fill="both", expand=True)
        self.pill = self._make_pill()
        self.tiles = tk.Frame(self.text, bg=T.NOTICE_CARD)
        self.tile_cards, self.tile_heads, self.tile_texts = [], [], []
        for head, body in TILES:
            tc = RoundFrame(self.tiles, fill=T.NOTICE_TILE, outline=T.NOTICE_TILE, radius=7, pad=TILE_PAD)
            h = tk.Label(tc.inner, text=head.upper(), bg=T.NOTICE_TILE, fg=T.NOTICE_TILE_HEAD, font=T.font(9, "bold"),
                         anchor="w", justify="left")
            h.pack(side="top", fill="x", pady=(0, px(3)))
            b = tk.Label(tc.inner, text=body, bg=T.NOTICE_TILE, fg=T.NOTICE_TILE_TEXT, font=T.font(10), anchor="nw",
                         justify="left")
            b.pack(side="top", fill="both", expand=True)
            self.tile_cards.append(tc)
            self.tile_heads.append(h)
            self.tile_texts.append(b)
        self.cols = None
        self._laid_w = None
        self._layout(px(3 * 140))
        self._fill()
        for w in [self.text, self.pill, self.tiles] + self.tile_heads + self.tile_texts:
            w.bind("<MouseWheel>", self._wheel)
        for tc in self.tile_cards:
            tc.inner.bind("<MouseWheel>", self._wheel)
            tc.back.bind("<MouseWheel>", self._wheel)
        self.text.bind("<Configure>", self._on_text_size, add="+")
        self._tick()

    def _make_pill(self):
        ""
        f = T.font(8, "bold")
        fm = tkfont.Font(root=self, font=f)
        w, h = fm.measure(PILL) + px(16), fm.metrics("linespace") + px(4)
        c = tk.Canvas(self.text, width=w, height=h, bg=T.NOTICE_CARD, highlightthickness=0, bd=0)
        round_rect(c, 1, 1, w - 1, h - 1, h / 2, fill=T.NOTICE_PILL_BG, outline=T.NOTICE_PILL_EDGE, width=1)
        c.create_text(w / 2, h / 2, text=PILL, fill=T.NOTICE_PILL, font=f)
        return c

    def _on_text_size(self, _e=None):
        self._layout(self._text_width())
        if not self._shown:
            self.after_idle(self._first_shown)

    def _first_shown(self):
        ""
        if self._shown or not self.winfo_viewable():
            return
        self._shown = True
        self.update_idletasks()
        short = self.overflow()
        if short > 0 and self.on_short:
            self.on_short(short)

    def _text_width(self):
        ""
        return self.text.winfo_width() - 2 * int(self.text.cget("padx")) - px(4)

    def _layout(self, width):
        ""
        if width <= px(TILE_MIN_W) // 2 or width == self._laid_w:
            return
        self._laid_w = width
        gap = px(TILE_GAP)
        cols = tile_columns(width, px(TILE_MIN_W), gap)
        tile_w = (width - (cols - 1) * gap) // cols
        for b in self.tile_texts:
            b.configure(wraplength=max(1, tile_w - 2 * px(TILE_PAD)))
        for i in range(3):
            self.tiles.columnconfigure(i, minsize=0)
        for i, tc in enumerate(self.tile_cards):
            tc.grid_forget()
            if cols == 3:
                tc.grid(row=0, column=i, sticky="nsew", padx=(0 if i == 0 else gap, 0))
                self.tiles.columnconfigure(i, minsize=tile_w + (0 if i == 0 else gap))
            else:
                tc.grid(row=i, column=0, sticky="nsew", pady=(0 if i == 0 else gap, 0))
        if cols == 1:
            self.tiles.columnconfigure(0, minsize=width)
        self.cols = cols

    def _fill(self):
        t = self.text
        t.tag_configure("pill", spacing1=px(2), spacing3=px(8))
        t.tag_configure("title", font=(T.FONT_TITLE, 15, "bold"), foreground=T.NOTICE_TITLE, spacing3=px(8))
        t.tag_configure("lead", font=T.font(10), foreground=T.NOTICE_LEAD, spacing2=px(1), spacing3=px(12))
        t.tag_configure("tiles", spacing3=px(12))
        t.tag_configure("pointer", font=T.font(9), foreground=T.NOTICE_LEAD, spacing3=px(8))
        t.tag_configure("legal", font=T.font(8), foreground=T.MUTED)
        t.window_create("end", window=self.pill, align="top")
        t.insert("end", "\n", "pill")
        t.tag_add("pill", "1.0", "1.end")
        t.insert("end", TITLE + "\n", "title")
        t.insert("end", LEAD + "\n", "lead")
        line = t.index("end-1c")
        t.window_create("end", window=self.tiles, align="top")
        t.insert("end", "\n", "tiles")
        t.tag_add("tiles", line, line + " lineend")
        t.insert("end", POINTER + "\n", "pointer")
        t.insert("end", DISCLAIMER + " " + SEE_LICENCE, "legal")
        t.configure(state="disabled")

    def _scrolled(self, first, last):
        ""
        self.bar.set(first, last)
        need = float(first) > 0.0 or float(last) < 1.0
        if need != self.scrolls:
            self.scrolls = need
            if need:
                self.bar.pack(side="right", fill="y", expand=True)
            else:
                self.bar.pack_forget()

    def _wheel(self, e):
        if self.scrolls:
            self.text.yview_scroll(int(-e.delta / 120) or (-1 if e.delta > 0 else 1), "units")
        return "break"

    def overflow(self):
        ""
        t = self.text
        try:
            need = t.count("1.0", "end", "update", "ypixels")
        except tk.TclError:
            return 0
        need = (need[0] if isinstance(need, tuple) else need) or 0
        return max(0, need + 2 * int(t.cget("pady")) - t.winfo_height())

    def _tick(self):
        ""
        self._after = None
        self.continue_btn.configure_button(text=NT.count_label(CONTINUE, self.left), enabled=self.left <= 0)
        if self.left > 0:
            self.left -= 1
            self._after = self.after(1000, self._tick)

    def _continue(self):
        if self.left <= 0:
            self.on_continue()

    def _quit(self):
        self.on_quit()

    def destroy(self):
        if self._after is not None:
            try:
                self.after_cancel(self._after)
            except tk.TclError:
                pass
            self._after = None
        super().destroy()
