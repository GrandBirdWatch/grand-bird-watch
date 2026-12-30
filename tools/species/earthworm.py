"""A tapered, segmented earthworm. The origin is the bill contact in metres."""
import numpy as np

NAME = 'gbw_blackbird_worm'
MODEL = 0xe30cd03295958f4a
PALETTE = {'skin': '3,0', 'saddle': '4,2', 'ring': '2,0'}


def geometry():
    sides = 10
    rows = 97
    angles = np.arange(sides) * 2.*np.pi / sides
    vertices, faces = [], []
    for i, s in enumerate(np.linspace(0., 1., rows)):
        x = .0035 * np.sin(2.4*np.pi*s) * s
        y = .006 * np.sin(2.2*np.pi*s) * s
        r = .00165 * (.89 + .11*np.cos(i*np.pi/2))
        r *= min(1., (.001 + min(s, 1-s))**.5 * 3.8)
        saddle = .25 < s < .37
        if saddle:
            r *= 1.23
        vertices.extend(zip(x + r*np.cos(angles), y + r*np.sin(angles), np.full(sides, -.062*s)))
        if i:
            material = 'saddle' if saddle else 'ring' if i % 8 == 2 else 'skin'
            for j in range(sides):
                a = (i-1)*sides+j
                b = (i-1)*sides+(j+1)%sides
                faces.extend([(material, a, a+sides, b), (material, b, a+sides, b+sides)])
    last = (rows - 1)*sides
    for j in range(1, sides-1):
        faces.extend([('skin', 0, j, j+1), ('skin', last, last+j+1, last+j)])
    return np.array(vertices), faces


def write_obj(path):
    vertices, faces = geometry()
    with path.open('w', encoding='ascii') as f:
        for x, y, z in vertices:
            f.write(f'v {x} {y} {z}\n')
        for material, a, b, c in faces:
            f.write(f'usemtl {material}\nf {a+1} {b+1} {c+1}\n')
