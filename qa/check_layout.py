"""Check the actual viewport inside each frame, independent of desktop window limits."""
import html
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


def check():
    browser = next((shutil.which(name) for name in ("google-chrome", "chromium", "chrome", "msedge")
                    if shutil.which(name)), None)
    if not browser:
        raise SystemExit("Для проверки нужен Chrome, Chromium или Edge")
    report = (Path(__file__).resolve().parents[1] / "docs" / "GameShift-Example.html").read_text(encoding="utf-8")
    if re.search(r"<script|<iframe|\s(?:src|href)\s*=", report, flags=re.I):
        raise ValueError("Для проверки нужен автономный отчёт")
    sizes = (320, 360, 390, 412, 480, 720, 768, 1080)
    frames = "".join(f'<iframe width="{w}" height="3200" srcdoc="{html.escape(report)}"></iframe>'
                     for w in sizes)
    # Instrument only this test harness. The exported report has no scripts.
    wrapper = """<!doctype html><meta charset="utf-8"><style>iframe{border:0;display:block}</style>""" + frames + """
<script>
window.addEventListener("load", () => {
  for(const frame of document.querySelectorAll("iframe")) {
    const d=frame.contentDocument, viewport=d.documentElement;
    const width=viewport.clientWidth;
    const rows=d.querySelectorAll("section:first-of-type tbody tr");
    const cells=d.querySelectorAll("section:first-of-type td, p, header, h1");
    const fits=Array.from(cells).every(node=>{
      const r=node.getBoundingClientRect();
      return r.width>0 && r.height>0 && r.left>=0 && r.right<=width+0.5
        && node.scrollWidth<=node.clientWidth+1;
    });
    const charts=d.querySelectorAll("section:first-of-type i[style]");
    const visibleBars=Array.from(charts).every(node=>{
      const r=node.getBoundingClientRect();
      return r.width>0 && r.height>0 && r.left>=0 && r.right<=width+0.5;
    });
    const ok=charts.length===14 && visibleBars && width===Number(frame.width) && viewport.scrollWidth===width
      && rows.length===7 && cells.length>=35 && fits;
    const result=document.createElement("output");
    result.textContent=[frame.width,width,viewport.scrollWidth,ok?"OK":"FAIL"].join(" ");
    document.body.appendChild(result);
  }
});
</script>"""
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "layout.html"
        path.write_text(wrapper, encoding="utf-8")
        dom = subprocess.run([browser, "--headless", "--no-first-run", "--disable-background-networking",
                              f"--user-data-dir={temp}/profile", "--window-size=1280,1600",
                              "--virtual-time-budget=3000", "--dump-dom", path.as_uri()],
                             stdout=subprocess.PIPE, check=True, timeout=60).stdout.decode("utf-8")
    results = re.findall(r"<output>([0-9 A-Z]+)</output>", dom)
    print("Задано / ширина окна / ширина страницы / результат", *results, sep="\n")
    if results != [f"{w} {w} {w} OK" for w in sizes]:
        raise SystemExit("Проверьте ширину страницы и видимость ячеек сравнения")


if __name__ == "__main__":
    check()
