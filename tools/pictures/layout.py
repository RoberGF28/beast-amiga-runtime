# The frame is 320 x 216 Amiga pixels; all layout is in units of 1/8 pixel of a 401-pixel-wide
# picture of it, so FRAME_W = 401 * 8.
FRAME_W = 401 * 8
FRAME_H = FRAME_W * 216 / 320
# "c" units (owl, ring, sphere) -> frame units: x * C_S + C_X
C_S, C_X, C_Y = 8 / 7, 712, 280
