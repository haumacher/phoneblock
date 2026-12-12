import gzip
import json
from pathlib import Path

web = Path("../build/linux-host/web")
source = json.loads(Path("../i18n/l10n/ui/ui_en.arb").read_text(encoding="utf-8"))
pack = json.loads((web / "ui_en.json").read_text(encoding="utf-8"))
expected = {
    key: value for key, value in source.items()
    if (key == "@@locale" or not key.startswith("@"))
    and not key.startswith("status.system.display.")
}
assert pack == expected, "Linux pack must retain all non-display strings"
assert any(key.startswith("status.system.display.") for key in source)
with gzip.open(web / "index.html.gz", "rt", encoding="utf-8") as f:
    page = f.read()
assert "display.js" not in page and "PBDisplay" not in page
assert "status.system.display." not in page
print("test_linux_web_assets: all checks passed")
