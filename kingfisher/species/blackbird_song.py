"""Chinese Blackbird song. Use the same continuous recording as the runtime."""
from pathlib import Path
import wave

import numpy as np
from scipy.ndimage import gaussian_filter1d
from scipy.signal import butter, sosfiltfilt
from scipy.spatial.transform import Rotation

from blackbird_walk import ground_pose
from dive import rotate
from sculpt import smooth


def phrasing(t):
    with wave.open(str(Path(__file__).resolve().parents[1] / 'runtime/XC1180530.wav')) as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(), wav.getnframes()) != (1, 2, 48000, 235200):
            raise ValueError('Expected the continuous Shanghai blackbird song')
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


def animate(model, q, t):
    # Gape range and lifted posture from Larske's Turdus merula singing
    # footage (2.15–3.75 s). Timing follows T. mandarinus XC1180530.
    seconds = t * 4.9
    rise = smooth(0., .25, seconds) * smooth(4.90, 4.54, seconds)
    gape, breath = phrasing(t)
    bones = {node['name']: i for i, node in enumerate(model.g['nodes'])}
    q = ground_pose(model, q, t, 4.9)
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
