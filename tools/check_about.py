"""Decode the rendered About screen and verify the exact Maker Tools URL."""
from pathlib import Path
import argparse
import cv2

EXPECTED = "https://thelastoutpostworkshop.github.io/makertools/"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("screen", type=Path)
    args = parser.parse_args()
    image = cv2.imread(str(args.screen))
    if image is None or image.shape[:2] != (272, 480):
        raise SystemExit("Expected a 480 x 272 screen")
    decoders = [cv2.QRCodeDetector()]
    if hasattr(cv2, "QRCodeDetectorAruco"):
        decoders.append(cv2.QRCodeDetectorAruco())
    for detector in decoders:
        url, _, _ = detector.detectAndDecode(image)
        if url != EXPECTED:
            raise SystemExit(f"Expected {EXPECTED}, decoded {url!r}")
        print(type(detector).__name__, url)


if __name__ == "__main__":
    main()
