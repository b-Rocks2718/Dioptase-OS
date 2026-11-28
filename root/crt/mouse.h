#ifndef MOUSE_H
#define MOUSE_H

/*
 * Decode PS/2 mouse event words returned by getmouse(). Layout from
 * docs/devices.md "PS/2 Mouse":
 *   bit 0 left, bit 1 right, bit 2 middle (1 = held at the time of the event)
 *   bit 3 always 1, so a real event is never 0
 *   byte 1 DX, byte 2 DY, byte 3 WHEEL, each signed 8-bit
 * Motion is in 640x480 screen pixels with +DY moving down; +WHEEL is a scroll
 * toward the user. Button bits are state, not edges: compare with the previous
 * event's buttons to detect presses and releases.
 */

#define MOUSE_BUTTON_LEFT   0x1
#define MOUSE_BUTTON_RIGHT  0x2
#define MOUSE_BUTTON_MIDDLE 0x4
#define MOUSE_BUTTON_MASK   0x7

#define MOUSE_BUTTONS(ev) ((ev) & MOUSE_BUTTON_MASK)

#define MOUSE_DELTA_MASK 0xFFu
#define MOUSE_DELTA_SIGN 0x80

/* Extract an unsigned byte. Flipping its sign bit biases the range to
 * 0..255, so the conversion to int fits and subtracting the bias sign-extends. */
#define MOUSE_SIGNED_BYTE(ev, shift) \
  ((int)((((unsigned)(ev) >> (shift)) & MOUSE_DELTA_MASK) ^ MOUSE_DELTA_SIGN) \
   - MOUSE_DELTA_SIGN)

#define MOUSE_DX(ev)    MOUSE_SIGNED_BYTE(ev, 8)
#define MOUSE_DY(ev)    MOUSE_SIGNED_BYTE(ev, 16)
#define MOUSE_WHEEL(ev) MOUSE_SIGNED_BYTE(ev, 24)

#endif // MOUSE_H
