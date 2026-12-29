"""web.html -> a C array."""
import sys

with open(sys.argv[1], "rb") as page, open(sys.argv[2], "w", encoding="ascii") as out:
    out.write("/* Made by tools/embed.py. */\nextern const char g_page[];\nconst char g_page[] = {" + ",".join(map(str, page.read())) + ",0};\n")
