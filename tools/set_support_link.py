import os
import sys

import cv2

ROMFS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "common", "romfs")
TEXT = os.path.join(ROMFS, "support.txt")
CODE = os.path.join(ROMFS, "skin", "support-qr.png")


def main():
    if len(sys.argv) != 2 or not (sys.argv[1] == "none" or sys.argv[1].startswith("https://")):
        print('usage: python tools/set_support_link.py https://your-page   (or "none" to close the store)')
        return 1
    link = sys.argv[1]
    if link == "none":
        for file in (TEXT, CODE):
            if os.path.exists(file):
                os.remove(file)
        print("The store now says the support page isn't open yet.")
        return 0
    code = cv2.QRCodeEncoder_create().encode(link)
    big = cv2.resize(code, None, fx=12, fy=12, interpolation=cv2.INTER_NEAREST)
    if cv2.QRCodeDetector().detectAndDecode(cv2.copyMakeBorder(big, 48, 48, 48, 48, cv2.BORDER_CONSTANT, value=255))[0] != link:
        print("The QR code did not read back correctly, so nothing was changed.")
        return 1
    cv2.imwrite(CODE, cv2.cvtColor(big, cv2.COLOR_GRAY2BGR))
    with open(TEXT, "w", encoding="utf-8", newline="\n") as f:
        f.write(link + "\n")
    print("The store now points to", link)
    return 0


if __name__ == "__main__":
    sys.exit(main())
