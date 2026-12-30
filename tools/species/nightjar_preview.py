"""Compare the nightjar's two outfits and resting motions after build_birds.py."""
import argparse
from pathlib import Path
import subprocess

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from build_birds import Model, clip, global_pose, inverse_bind, nightjar
from preview import BUILD
import bird_raster
from rig import skin

WIDTH, HEIGHT = 512, 296


def poses(source, kit, motion, frames):
    model = Model(source / f'crb_nightjar_{kit}_00.glb')
    rest = clip(model, 'perch', np.zeros(1), [89, 176])
    q = motion(model, np.repeat(rest, frames, axis=0), np.linspace(0., 1., frames))
    matrices = global_pose(model, q)[:, model.g['skins'][0]['joints']] @ inverse_bind(model)
    return model, matrices


def ground_view(model, size, span=.246, center=(0., -.015, -.025)):
    """Render skinned triangles and the actual ground plane at the game anchor."""
    width, height = size
    scale = width / span
    view = bird_raster.unit([-1., .105, .205])
    right = bird_raster.unit(np.cross([0., 1., 0.], view))
    axes = np.stack([right, -np.cross(view, right), view])
    rows, cols = np.indices((height, width))
    pixels = np.stack(((cols - width/2) / scale, (rows - height/2) / scale), axis=-1)
    origin = pixels @ axes[:2] + center
    distance = (-.0538 - origin[..., 1]) / view[1]
    ground = origin + distance[..., None] * view
    shade = np.exp(-((ground[..., 2] - .009) / .062)**2 - (ground[..., 0] / .035)**2)
    blend = np.clip((distance + .28) / .21, 0., 1.)
    backdrop = (np.array([222, 231, 228]) - blend[..., None] * [30, 41, 55]
                - shade[..., None] * [102, 96, 90]).astype(np.uint8)
    parts = list(zip(bird_raster.parts(model), model.parts(), strict=True))

    def render(mat):
        image, depth = backdrop.copy(), distance.copy()
        for ((_, _, _, uv, tris, tex), (name, a, _)) in parts:
            v, n = skin(model, a, mat)
            p = (v - center) @ axes.T
            p[:, :2] = p[:, :2] * scale + [width/2, height/2]
            bird_raster.draw(image, depth, p, n @ axes.T, uv, tris, tex,
                             name == 'feather', name == 'teeth', False)
        return Image.fromarray(image)

    return render


def sequence(source, kit, motion, frames):
    model, matrices = poses(source, kit, motion, frames)
    render = ground_view(model, (WIDTH * 2, HEIGHT * 2))
    return [render(mat).resize((WIDTH, HEIGHT), Image.Resampling.LANCZOS) for mat in matrices[:-1:3]]


def compare(source, out):
    out.mkdir(parents=True, exist_ok=True)
    # Both loops are played in real time at 20 fps. Use three breaths
    # and insert 0.45 s of neutral perch on either side of the 5.1 s call.
    day = sequence(source, 'f', nightjar.sleep, 241)
    night = sequence(source, 'm', nightjar.calling, 307)
    day += day[:40]
    night = [night[0]] * 9 + night + [night[0]] * 9
    base = Image.new('RGB', (WIDTH * 2 + 2, HEIGHT + 58), '#f8f7f0')
    draw = ImageDraw.Draw(base)
    label = ImageFont.truetype('msyhbd.ttc', 21)
    caption = ImageFont.truetype('msyh.ttc', 17)
    draw.rectangle((WIDTH, 0, WIDTH + 1, base.height), fill='#b7c7bf')
    for x, title, action in [(0, '夜鹰 · 白天', '闭眼伏栖'), (WIDTH + 2, '夜鹰 · 夜间', '白喉鼓动')]:
        draw.text((x + 20, HEIGHT + 28), title, fill='#142e31', font=label, anchor='lm')
        draw.text((x + WIDTH - 20, HEIGHT + 28), action, fill='#98502b', font=caption, anchor='rm')
    frames = []
    for left, right in zip(day, night, strict=True):
        frame = base.copy()
        frame.paste(left, (0, 0))
        frame.paste(right, (WIDTH + 2, 0))
        frames.append(frame)
    # Share the palette from an open-bill frame to avoid flickering feathers.
    palette = frames[32].quantize(256)
    frames = [f.quantize(palette=palette, dither=Image.Dither.NONE) for f in frames]
    frames[0].save(out / 'nightjar.gif', save_all=True, append_images=frames[1:],
                   duration=50, loop=0, optimize=False)
    print(f'Rendered {len(frames)} nightjar frames to {out}')


def reference_video(source, out, reference):
    """Compare the 2–10 s excerpt with the model and its XC815589 audio."""
    import cv2
    out.mkdir(parents=True, exist_ok=True)
    model, matrices = poses(source, 'm', nightjar.calling, 307)
    render = ground_view(model, (1440, 760), span=.24, center=(0., -.013, -.025))
    cap = cv2.VideoCapture(str(reference))
    if not cap.isOpened() or abs(cap.get(cv2.CAP_PROP_FPS) - 30.) > .01:
        raise ValueError('Expected the 30 fps field clip')
    cap.set(cv2.CAP_PROP_POS_FRAMES, 60)
    bg = Image.new('RGB', (1440, 872), '#182c2d')
    label = ImageFont.truetype('msyhbd.ttc', 22)
    regular = ImageFont.truetype('msyh.ttc', 18)
    draw = ImageDraw.Draw(bg)
    draw.text((25, 29), '夜鹰实拍   /   bl伯劳', font=label, anchor='lm', fill='white')
    draw.text((745, 29), '夜鹰模型   /   XC815589 实地录音', font=label, anchor='lm', fill='white')
    draw.text((25, 841), '原速  ·  30 fps     两段鸣叫从首次鼓喉对齐，后续各自保持原有节奏。',
              font=regular, anchor='lm', fill='#e2e6da')
    audio = Path(__file__).resolve().parents[2] / 'assets/audio/nightjar/XC815589.wav'
    command = ['ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24',
               '-s', '1440x872', '-r', '30', '-i', '-', '-i', str(audio),
               '-filter_complex', '[1:a]adelay=1750:all=1,apad=whole_dur=8[call]',
               '-map', '0:v', '-map', '[call]', '-c:a', 'aac', '-c:v', 'libx264', '-t', '8',
               '-pix_fmt', 'yuv420p', '-crf', '17', '-movflags', '+faststart', str(out/'nightjar.mp4')]
    # First XC syllable at .225 s plus the gorget's .027 s lag places
    # the first pulse at field time 4.00 s for a 3.75 s start.
    with subprocess.Popen(command, stdin=subprocess.PIPE) as encoder:
        for i in range(60, 300):
            ok, raw = cap.read()
            if not ok or raw.shape[:2] != (720, 1280):
                raise ValueError('Expected 1280×720 footage through 10 seconds')
            still = Image.fromarray(cv2.cvtColor(raw, cv2.COLOR_BGR2RGB))
            bird = render(matrices[np.clip(i * 2 - 225, 0, 306)])
            page = bg.copy()
            for x, image, full, face in [
                (0, still, (0, 212, 792, 630), (501, 260, 797, 412)),
                (720, bird, (0, 0, 1440, 760), (894, 90, 1430, 365)),
            ]:
                page.paste(image.crop(full).resize((720, 380), Image.Resampling.LANCZOS), (x, 58))
                page.paste(image.crop(face).resize((720, 370), Image.Resampling.LANCZOS), (x, 442))
            ImageDraw.Draw(page).text((1410, 841), f'{i/30:.2f} s', font=label,
                                      anchor='rm', fill='white')
            encoder.stdin.write(page.tobytes())
            if i == 120:
                page.save(out/'nightjar.png')
        encoder.stdin.close()
        if encoder.wait():
            raise RuntimeError('Video encoding failed')
    cap.release()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=BUILD / 'kingfisher/flock')
    parser.add_argument('--out', type=Path, default=BUILD / 'bird-preview')
    parser.add_argument('--reference', type=Path, help='Optional local yeying.mp4')
    args = parser.parse_args()
    compare(args.source, args.out)
    if args.reference:
        reference_video(args.source, args.out, args.reference)
