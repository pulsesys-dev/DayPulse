# Builds DayPulse-Flasher.html: esptool-js bundle + firmware image in one offline file.
import base64, sys
tpl = open(sys.argv[1]).read(); js = open(sys.argv[2]).read(); fw = open(sys.argv[3], "rb").read()
ver = sys.argv[5]
out = tpl.replace("/*ESPTOOL*/", js.replace("</script", "<\\/script")).replace("__FW_B64__", base64.b64encode(fw).decode()).replace("__VERSION__", ver)
open(sys.argv[4], "w").write(out)
print("flasher", len(out) // 1024, "KB")
