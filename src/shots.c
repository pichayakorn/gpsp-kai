/* shots.c - screenshots of the whole PSP screen, for the README
 *
 * Copyright (C) 2026 gpSP kai contributors
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 */

/*
 * Only in `make SHOTS=1` test builds, never in releases. Hold L and R and
 * press SELECT: the screen as shown, 480 x 272, is saved as a 24-bit BMP to
 * ms0:/PICTURE/gpSP kai/, where the XMB's Photo menu shows it. A thread
 * watches the buttons, so every screen can be shot, games included.
 */

#include "common.h"

#ifdef SHOTS

#define SHOT_W     480
#define SHOT_H     272
#define SHOT_DIR   "ms0:/PICTURE/gpSP kai"
#define SHOT_COMBO (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)

static u8 *shot_rgb;  /* bottom-up BGR rows, as a BMP keeps them */

static void shot_pixel(u8 *out, const void *vram, int format, int i)
{
  u32 r, g, b;

  if(format == PSP_DISPLAY_PIXEL_FORMAT_8888)
  {
    u32 c = ((const u32 *)vram)[i];
    r = c & 0xFF;
    g = (c >> 8) & 0xFF;
    b = (c >> 16) & 0xFF;
  }
  else
  {
    u32 c = ((const u16 *)vram)[i];
    if(format == PSP_DISPLAY_PIXEL_FORMAT_565)
    {
      r = (c & 0x1F) << 3;
      g = ((c >> 5) & 0x3F) << 2;
      b = ((c >> 11) & 0x1F) << 3;
    }
    else if(format == PSP_DISPLAY_PIXEL_FORMAT_5551)
    {
      r = (c & 0x1F) << 3;
      g = ((c >> 5) & 0x1F) << 3;
      b = ((c >> 10) & 0x1F) << 3;
    }
    else
    {
      r = (c & 0xF) << 4;
      g = ((c >> 4) & 0xF) << 4;
      b = ((c >> 8) & 0xF) << 4;
    }
    r |= r >> 5;
    g |= g >> 6;
    b |= b >> 5;
  }
  out[0] = b;
  out[1] = g;
  out[2] = r;
}

static void shot_le32(u8 *p, u32 v)
{
  p[0] = v;
  p[1] = v >> 8;
  p[2] = v >> 16;
  p[3] = v >> 24;
}

static void shot_take(void)
{
  void *top;
  int width, format, x, y, n;
  u8 header[54];
  char path[MAX_PATH];
  SceUID fd;

  /* the shown buffer, copied at once so the next frame can't tear it */
  sceDisplayGetFrameBuf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE);
  if(!top || (width < SHOT_W))
    return;
  top = (void *)((u32)top | 0x40000000);  /* uncached: what the display reads */
  for(y = 0; y < SHOT_H; y++)
    for(x = 0; x < SHOT_W; x++)
      shot_pixel(shot_rgb + ((SHOT_H - 1 - y) * SHOT_W + x) * 3, top, format, y * width + x);

  sceIoMkdir("ms0:/PICTURE", 0777);
  sceIoMkdir(SHOT_DIR, 0777);
  for(n = 1; n < 10000; n++)
  {
    SceIoStat st;
    snprintf(path, sizeof(path), SHOT_DIR "/kai_%04d.bmp", n);
    if(sceIoGetstat(path, &st) < 0)
      break;
  }
  if(n >= 10000)
    return;

  memset(header, 0, sizeof(header));
  header[0] = 'B';
  header[1] = 'M';
  shot_le32(header + 2, sizeof(header) + SHOT_W * SHOT_H * 3);
  shot_le32(header + 10, sizeof(header));
  shot_le32(header + 14, 40);
  shot_le32(header + 18, SHOT_W);
  shot_le32(header + 22, SHOT_H);
  header[26] = 1;
  header[28] = 24;
  shot_le32(header + 34, SHOT_W * SHOT_H * 3);

  fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
  if(fd < 0)
    return;
  sceIoWrite(fd, header, sizeof(header));
  sceIoWrite(fd, shot_rgb, SHOT_W * SHOT_H * 3);
  sceIoClose(fd);
}

static int shot_thread(SceSize args, void *argp)
{
  u32 was = 0;

  while(1)
  {
    SceCtrlData pad;
    u32 now;

    sceCtrlPeekBufferPositive(&pad, 1);
    now = ((pad.Buttons & SHOT_COMBO) == SHOT_COMBO) && (pad.Buttons & PSP_CTRL_SELECT);
    if(now && !was)
      shot_take();
    was = now;
    sceKernelDelayThread(20000);
  }
  return 0;
}

/* Before the game buffer, which takes all the memory left on a PSP-1000 */
void shots_init(void)
{
  SceUID th;

  shot_rgb = malloc(SHOT_W * SHOT_H * 3);
  if(!shot_rgb)
    return;
  th = sceKernelCreateThread("shots", shot_thread, 0x10, 0x1000, 0, NULL);
  if(th >= 0)
    sceKernelStartThread(th, 0, NULL);
}

#endif
