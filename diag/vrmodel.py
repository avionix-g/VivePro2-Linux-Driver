"""Display model from a vrdump JSON, in SteamVR's conventions as measured on scanout.

- Panel UV: per-eye viewport, v = 0 at the top row.
- Render UV (ComputeDistortion output): v = 1 at the top.
- Raw projection: top/bottom are downward-positive tangents, so tan_up = -bottom + v * (bottom - top).
"""
import math

import numpy as np


class Eye:
    def __init__(self, dump, name):
        e = dump["eyes"][name]
        self.name = name
        self.width = e["viewport"][2]
        pr = e["projection_raw"]
        self.l, self.r, self.t, self.b = pr["left"], pr["right"], pr["top"], pr["bottom"]
        pts = e["distortion"]
        n = int(round(math.sqrt(len(pts))))
        self.n = n
        self.ch = {c: np.array([p[c] for p in pts], dtype=np.float64).reshape(n, n, 2) for c in "rgb"}

    def sample(self, c, u, v):
        """Bilinear render UV of channel c at panel (u, v)."""
        grid = self.ch[c]
        x = np.clip(np.asarray(u) * (self.n - 1), 0, self.n - 1.000001)
        y = np.clip(np.asarray(v) * (self.n - 1), 0, self.n - 1.000001)
        i, j = x.astype(int), y.astype(int)
        fx, fy = (x - i)[..., None], (y - j)[..., None]
        return (
            grid[j, i] * (1 - fx) * (1 - fy)
            + grid[j, i + 1] * fx * (1 - fy)
            + grid[j + 1, i] * (1 - fx) * fy
            + grid[j + 1, i + 1] * fx * fy
        )

    def render_uv(self, tan_right, tan_up):
        return np.array([(tan_right - self.l) / (self.r - self.l), (tan_up + self.b) / (self.b - self.t)])

    def tangents(self, ruv):
        return self.l + ruv[..., 0] * (self.r - self.l), -self.b + ruv[..., 1] * (self.b - self.t)

    def solve(self, f, p=(0.5, 0.5)):
        """Newton solve f(u, v) == 0."""
        u, v = p
        h = 1e-4
        for _ in range(50):
            f0 = f(u, v)
            J = np.column_stack([(f(u + h, v) - f0) / h, (f(u, v + h) - f0) / h])
            du, dv = np.linalg.solve(J, f0)
            u, v = u - du, v - dv
            if abs(du) + abs(dv) < 1e-9:
                break
        return u, v

    def panel_of_direction(self, right_deg, up_deg):
        target = self.render_uv(math.tan(math.radians(right_deg)), math.tan(math.radians(up_deg)))
        return self.solve(lambda u, v: self.sample("g", u, v) - target)

    def direction_at(self, u, v):
        tx, ty = self.tangents(self.sample("g", u, v))
        return math.degrees(math.atan(tx)), math.degrees(math.atan(ty))

    def ca_null(self):
        """Panel UV where red and blue coincide: the lens model's optical axis."""
        return self.solve(lambda u, v: self.sample("r", u, v) - self.sample("b", u, v))
