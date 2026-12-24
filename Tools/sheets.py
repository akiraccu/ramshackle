"""Puts tour pictures side by side. Usage: sheets.py out.jpg 01 02 ... (the numbers at the start of each picture's name)."""
import glob, os, sys
from PIL import Image
folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "shots")
files = [f for key in sys.argv[2:] for f in sorted(glob.glob(os.path.join(folder, f"tour_{key}_*.png")))]
sheet = Image.new("RGB", (1920, 540 * ((len(files) + 1) // 2)))
for i, f in enumerate(files):
    sheet.paste(Image.open(f).convert("RGB").resize((960, 540)), ((i % 2) * 960, (i // 2) * 540))
sheet.save(os.path.join(folder, sys.argv[1]), quality=88)
