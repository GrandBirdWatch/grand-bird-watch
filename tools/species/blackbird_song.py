"""Chinese Blackbird song. Use the same continuous recording as the runtime."""
from pathlib import Path
import wave

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.signal import butter, sosfiltfilt
from scipy.spatial.transform import Rotation

from blackbird_walk import ground_pose
from flock import BLACKBIRD_SONGS
from dive import rotate
from sculpt import smooth


def song_path(take):
    return str(Path(__file__).resolve().parents[2] / 'assets/audio/blackbird' / (take + '.wav'))


def intervals(take):
    with wave.open(song_path(take)) as wav:
        frames, extra = divmod(wav.getnframes(), 800)
        if extra or not frames or (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, 48000):
            raise ValueError(f'Expected 48 kHz mono with complete 60 Hz intervals for {take}')
        return frames


def phrasing(t, take=BLACKBIRD_SONGS[0]):
    with wave.open(song_path(take)) as wav:
        pcm = np.frombuffer(wav.readframes(wav.getnframes()), '<i2').astype(float)
    # Isolate the whistled notes for analysis only. Playback keeps the
    # background and tone of the unfiltered field recording.
    signal = sosfiltfilt(butter(4, [1300., 7800.], btype='bandpass', fs=48000, output='sos'), pcm)
    rms = np.sqrt(np.mean(signal.reshape(-1, 800)**2, axis=1))
    # Start opening about one frame before the whistle. Drop almost shut
    # between notes, completely shut between phrases and through the lead-out.
    env = np.clip(np.log(np.maximum(1., rms / 390.)) / np.log(9000. / 390.), 0., 1.)
    gape = gaussian_filter1d(env ** .65, .78)
    breath = gaussian_filter1d(env, 4.)
    x = np.arange(len(env), dtype=float)
    return (np.interp(t * len(env) + .5, x, y, left=0., right=0.) for y in (gape, breath))


def animate(model, q, t, take=BLACKBIRD_SONGS[0]):
    # Gape range and lifted posture from Larske's Turdus merula singing
    # footage (2.15–3.75 s). Time each take against its own T. mandarinus recording.
    duration = intervals(take) / 60.
    seconds = t * duration
    rise = smooth(0., .25, seconds) * smooth(duration, duration - .36, seconds)
    gape, breath = phrasing(t, take)
    bones = {node['name']: i for i, node in enumerate(model.g['nodes'])}
    q = ground_pose(model, q, t, duration)
    tilt = (14. + 8. * breath + 1.8 * gape) * rise
    for name, weight in [('Spine1', .09), ('Neck0', .17), ('Neck2', .25), ('Head', .49)]:
        rotate(model, q, bones['SKEL_' + name], -tilt * weight)
    look = -5. + 8. * smooth(.91, 1.23, seconds) - 5. * smooth(2.68, 2.96, seconds)
    rotate(model, q, bones['SKEL_Head'], look * rise, 'y')
    rotate(model, q, bones['SKEL_Tail0'], (1.5 + 3. * breath) * rise)
    jaw = bones['FACIAL_C_Jaw']
    q[:, jaw] = (Rotation.from_quat(q[:, jaw]) *
                 Rotation.from_euler('x', 32. * gape, degrees=True)).as_quat()
    return q
