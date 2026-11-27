"""Genera las imágenes de muestra sintéticas de VisionLab (PIL + numpy)."""
from pathlib import Path
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[1]
SAMPLES = ROOT / "samples"
SAMPLES.mkdir(exist_ok=True)
(SAMPLES / "calibracion").mkdir(exist_ok=True)
rng = np.random.default_rng(12345)


def save(img: Image.Image, name: str) -> None:
    img.save(SAMPLES / name)
    print("saved", name, img.size)


def add_noise(img: Image.Image, sigma: float = 8.0) -> Image.Image:
    arr = np.asarray(img).astype(np.int16)
    noise = rng.normal(0, sigma, arr.shape[:2])[..., None]
    arr = np.clip(arr + noise, 0, 255).astype(np.uint8)
    return Image.fromarray(arr)


def coins() -> Image.Image:
    w, h = 900, 600
    bg = np.zeros((h, w, 3), np.uint8)
    for y in range(h):
        for x in range(w):
            bg[y, x] = (58 + int(12 * math.sin(x / 90)), 62 + int(10 * math.cos(y / 70)), 70)
    img = Image.fromarray(bg).filter(ImageFilter.GaussianBlur(1.2))
    d = ImageDraw.Draw(img)
    spots = [(180, 220, 90), (390, 180, 78), (620, 250, 100), (300, 430, 85), (570, 460, 72), (770, 120, 60)]
    for cx, cy, r in spots:
        for k in range(r, 0, -1):
            shade = int(110 + 120 * (k / r))
            d.ellipse((cx - k, cy - k, cx + k, cy + k), fill=(shade, int(shade * 0.86), int(shade * 0.42)))
        d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=(70, 55, 25), width=3)
        d.ellipse((cx - r * 0.45, cy - r * 0.5, cx - r * 0.05, cy - r * 0.15), fill=(235, 225, 170))
    return add_noise(img, 5)


def document() -> Image.Image:
    w, h = 900, 650
    img = Image.new("RGB", (w, h), (238, 238, 232))
    d = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype("arial.ttf", 22)
        small = ImageFont.truetype("arial.ttf", 18)
    except OSError:
        font = ImageFont.load_default()
        small = font
    d.text((60, 45), "Laboratorio de Vision Artificial", fill=(25, 25, 35), font=font)
    d.text((60, 85), "Documento de prueba con sombra y texto", fill=(40, 40, 50), font=small)
    y = 140
    for i in range(22):
        length = int(650 - 90 * abs(math.sin(i * 1.7)))
        d.text((60, y), " ".join(["vision"] * (length // 95)), fill=(40, 40, 45), font=small)
        y += 22
    arr = np.asarray(img).astype(np.float32)
    # Sombra diagonal suave (gradiente de iluminación).
    yy, xx = np.mgrid[0:h, 0:w]
    shade = 0.45 + 0.55 * np.clip((xx + yy) / (w + h), 0, 1)
    arr = arr * shade[..., None]
    return add_noise(Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)), 3)


def dark_image() -> Image.Image:
    base = document().resize((720, 520))
    arr = np.asarray(base).astype(np.float32) * 0.18
    arr = np.clip(arr + rng.normal(0, 2.5, arr.shape), 0, 255)
    return Image.fromarray(arr.astype(np.uint8))


def texture() -> Image.Image:
    w, h = 700, 700
    yy, xx = np.mgrid[0:h, 0:w]
    arr = (128 + 60 * np.sin(xx / 7.0) * np.cos(yy / 11.0) + rng.normal(0, 25, (h, w)))
    arr = np.clip(arr, 0, 255).astype(np.uint8)
    return Image.fromarray(np.dstack([arr, np.roll(arr, 3, 0), np.roll(arr, 5, 1)]))


def salt_pepper() -> Image.Image:
    base = coins().resize((720, 520))
    arr = np.asarray(base).copy()
    mask = rng.random((arr.shape[0], arr.shape[1]))
    arr[mask < 0.012] = 255
    arr[mask > 0.988] = 0
    return Image.fromarray(arr)


def chessboard(size=(1000, 700), squares_x=10, squares_y=7, square=70) -> Image.Image:
    img = Image.new("RGB", size, (245, 245, 245))
    d = ImageDraw.Draw(img)
    ox = (size[0] - squares_x * square) // 2
    oy = (size[1] - squares_y * square) // 2
    for r in range(squares_y):
        for c in range(squares_x):
            if (r + c) % 2 == 0:
                d.rectangle((ox + c * square, oy + r * square,
                             ox + (c + 1) * square, oy + (r + 1) * square), fill=(20, 20, 20))
    return img


def warp_perspective(img: Image.Image, H: np.ndarray, fill=(235, 235, 235)) -> Image.Image:
    """Warp con H (entrada -> salida) mediante muestreo inverso (bilineal simple)."""
    src = np.asarray(img).astype(np.float32)
    h, w = src.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w]
    ones = np.ones_like(xs)
    dst = np.stack([xs, ys, ones], axis=-1).reshape(-1, 3).T
    Hi = np.linalg.inv(H)
    mapped = Hi @ dst
    mapped /= mapped[2]
    sx = mapped[0].reshape(h, w)
    sy = mapped[1].reshape(h, w)
    valid = (sx >= 0) & (sx < w - 1) & (sy >= 0) & (sy < h - 1)
    x0 = np.clip(np.floor(sx), 0, w - 2).astype(np.int32)
    y0 = np.clip(np.floor(sy), 0, h - 2).astype(np.int32)
    fx = np.clip(sx - x0, 0, 1)[..., None]
    fy = np.clip(sy - y0, 0, 1)[..., None]
    p00 = src[y0, x0]
    p10 = src[y0, x0 + 1]
    p01 = src[y0 + 1, x0]
    p11 = src[y0 + 1, x0 + 1]
    out = (p00 * (1 - fx) * (1 - fy) + p10 * fx * (1 - fy) +
           p01 * (1 - fx) * fy + p11 * fx * fy)
    out[~valid] = fill
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def perspective(img: Image.Image, seed: int) -> Image.Image:
    local = np.random.default_rng(seed)
    w, h = img.size
    angle = math.radians(local.uniform(-12, 12))
    scale = local.uniform(0.88, 1.06)
    tx = local.uniform(-45, 45)
    ty = local.uniform(-35, 35)
    g = local.uniform(-4e-6, 4e-6)
    k = local.uniform(-4e-6, 4e-6)
    cos_a, sin_a = math.cos(angle), math.sin(angle)
    cx, cy = w / 2, h / 2
    # H = T(cx,cy) * P * R * S * T(-cx,-cy) * T(tx,ty)
    S = np.array([[scale, 0, 0], [0, scale, 0], [0, 0, 1.0]])
    R = np.array([[cos_a, -sin_a, 0], [sin_a, cos_a, 0], [0, 0, 1.0]])
    P = np.array([[1, 0, 0], [0, 1, 0], [g, k, 1.0]])
    T1 = np.array([[1, 0, -cx], [0, 1, -cy], [0, 0, 1.0]])
    T2 = np.array([[1, 0, cx + tx], [0, 1, cy + ty], [0, 0, 1.0]])
    H = T2 @ P @ R @ S @ T1
    return warp_perspective(img, H)


def main() -> None:
    save(coins(), "monedas.png")
    save(document(), "documento_sombra.png")
    save(dark_image(), "imagen_oscura.png")
    save(texture(), "textura.png")
    save(salt_pepper(), "ruido_sal_pimienta.png")
    board = chessboard()
    save(board, "tablero_ajedrez.png")
    for i in range(18):
        view = perspective(board, 100 + i)
        save(view, f"calibracion/tablero_{i + 1:02d}.png")


if __name__ == "__main__":
    main()
