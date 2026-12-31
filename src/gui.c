/* unofficial gameplaySP kai
 *
 * Copyright (C) 2006 Exophase <exophase@gmail.com>
 * Copyright (C) 2007 takka <takka@tfact.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public Licens e as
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

#include "common.h"
#include "ui/ui.h"

#define GPSP_CONFIG_FILENAME "gpsp.cfg"

// gpSP config file header (4 bytes max)
#define GPSP_CONFIG_HEADER     "gpSP"
#define GPSP_CONFIG_HEADER_U32 0x50537067
const u32 gpsp_config_ver = 0x00010000;
gpsp_config_t g_gpsp_config;

// Per-game config file header (4 bytes max)
#define GAME_CONFIG_HEADER     "gcfg"
#define GAME_CONFIG_HEADER_U32 0x67666367
const u32 game_config_ver = 0x00010000;
game_config_t g_game_config;

char g_default_rom_dir[MAX_PATH];
char g_default_save_dir[MAX_PATH];
char g_default_cfg_dir[MAX_PATH];
char g_default_ss_dir[MAX_PATH];
char g_default_cheat_dir[MAX_PATH];
u32 g_savestate_slot_num = 0;

char *msg[MSG_END];
char *msg_data; // the message strings, sized from the .msg file at load

static char m_font[MAX_PATH];
static char s_font[MAX_PATH];

static u32 parse_line(char *current_line, char *current_str);
static void get_timestamp_string(char *buffer, u16 msg_id, u16 year, u16 mon, u16 day, u16 wday, u16 hour, u16 min, u16 sec, u32 msec);
void save_ss_bmp(u16 *image);
void button_up_wait();
void init_gpsp_config();

// Default key map
const u32 gamepad_config_map_init[MAX_GAMEPAD_CONFIG_MAP] =
{
    BUTTON_ID_MENU,     /* △ */
    BUTTON_ID_B,        /* × */
    BUTTON_ID_A,        /* ○ */
    BUTTON_ID_FPS,      /* □ */
    BUTTON_ID_L,        /* [L] */
    BUTTON_ID_R,        /* [R] */
    BUTTON_ID_DOWN,     /* ↓ */
    BUTTON_ID_LEFT,     /* ← */
    BUTTON_ID_UP,       /* ↑ */
    BUTTON_ID_RIGHT,    /* → */
    BUTTON_ID_SELECT,   /* [SELECT] */
    BUTTON_ID_START,    /* [START] */
    BUTTON_ID_UP,       /* (↑) */
    BUTTON_ID_DOWN,     /* (↓) */
    BUTTON_ID_LEFT,     /* (←) */
    BUTTON_ID_RIGHT     /* (→) */
};

void init_game_config()
{
  u32 i;
  g_game_config.frameskip_type = auto_frameskip;
  g_game_config.frameskip_value = 9;
  g_game_config.random_skip = NO;
  g_game_config.clock_speed_number = 9;
  g_game_config.audio_buffer_size_number = 2;
  g_game_config.update_backup_flag = YES;
  for(i = 0; i < MAX_CHEATS; i++)
  {
    g_game_config.cheats_flag[i].cheat_active = NO;
    g_game_config.cheats_flag[i].cheat_name[0] = '\0';
  }
  memcpy(g_game_config.gamepad_config_map, gamepad_config_map_init, sizeof(gamepad_config_map_init));
  g_game_config.use_default_gamepad_map = YES;
  g_game_config.allocate_sensor = NO;
  g_game_config.rapidfire_speed = RAPIDFIRE_FAST;
  g_game_config.play_seconds = 0;
  g_game_config.last_played = 0;
  g_game_config.last_slot = 0;
}

void init_gpsp_config()
{
  int temp;
  g_gpsp_config.screen_mode = scaled_aspect;
  g_gpsp_config.screen_scale = 100;
  g_gpsp_config.screen_filter = filter_sharp_bilinear;  /* crisp at any scale (#74) */
  g_gpsp_config.screen_ratio = R4_3;
  g_gpsp_config.screen_interlace = PROGRESSIVE;
  g_gpsp_config.enable_audio = YES;
  g_gpsp_config.enable_analog = NO;
  g_gpsp_config.analog_sensitivity_level = 4;
  g_gpsp_config.enable_home = NO;
  memcpy(g_gpsp_config.gamepad_config_map, gamepad_config_map_init, sizeof(gamepad_config_map_init));
  memcpy(gamepad_config_map, g_gpsp_config.gamepad_config_map, sizeof(g_gpsp_config.gamepad_config_map));
  temp = g_gpsp_config.language;
  sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &temp);
  g_gpsp_config.language = temp;
  g_gpsp_config.emulate_core = ASM_CORE;
  g_gpsp_config.debug_flag = NO;
  g_gpsp_config.fake_fat = NO;
  g_gpsp_config.boot_mode = GAME_CART;
  g_gpsp_config.fast_forward_mode = FF_TOGGLE;
  g_gpsp_config.fast_forward_sound = YES;
  g_gpsp_config.show_fps = NO;
  g_gpsp_config.save_on_leave = YES;
  g_gpsp_config.side_bars = SIDE_BARS_BLACK;
  g_gpsp_config.confirm_button = CONFIRM_SYSTEM;
  g_gpsp_config.ff_speed = FF_SPEED_3X;
  g_gpsp_config.bios_note = YES;
  g_gpsp_config.show_recent = YES;
  g_gpsp_config.first_run_done = NO;
#if 0
  g_gpsp_config.solar_level = 0;
#endif
}

/*--------------------------------------------------------
  Load the per-game config file
--------------------------------------------------------*/
void load_game_config_file(void)
{
  char game_config_filename[MAX_FILE];
  char game_config_path[MAX_PATH];
  FILE_ID game_config_file;
  u32 header, ver;

  init_game_config();

  change_ext(gamepak_filename, game_config_filename, ".cfg");

  path_printf(game_config_path, sizeof(game_config_path), "%s/%s", g_default_cfg_dir, game_config_filename);

  FILE_OPEN(game_config_file, game_config_path, READ);

  if(FILE_CHECK_VALID(game_config_file))
  {
    FILE_READ_VARIABLE(game_config_file, header);
    if(header == GAME_CONFIG_HEADER_U32)
    {
      FILE_READ_VARIABLE(game_config_file, ver);
      switch(ver)
      {
        case 0x10000: /* 1.0 */
          FILE_READ_VARIABLE(game_config_file, g_game_config);
          if(g_game_config.use_default_gamepad_map == YES)
            memcpy(gamepad_config_map, g_gpsp_config.gamepad_config_map, sizeof(g_gpsp_config.gamepad_config_map));
          else
            memcpy(gamepad_config_map, g_game_config.gamepad_config_map, sizeof(g_game_config.gamepad_config_map));
          break;
      }
    }
  }
  FILE_CLOSE(game_config_file);
}

/*--------------------------------------------------------
  Load the gpSP config file
--------------------------------------------------------*/
s32 load_config_file()
{
  char gpsp_config_path[MAX_PATH];
  FILE_ID gpsp_config_file;
  u32 header, ver;

  init_gpsp_config();
  path_printf(gpsp_config_path, sizeof(gpsp_config_path), "%s/%s", main_path, GPSP_CONFIG_FILENAME);

  FILE_OPEN(gpsp_config_file, gpsp_config_path, READ);

  if(FILE_CHECK_VALID(gpsp_config_file))
  {
    FILE_READ_VARIABLE(gpsp_config_file, header);
    if(header != GPSP_CONFIG_HEADER_U32)
    {
      FILE_CLOSE(gpsp_config_file);
      return -1;
    }
    FILE_READ_VARIABLE(gpsp_config_file, ver);
    switch(ver)
    {
      case 0x10000: /* 1.0 */
        FILE_READ_VARIABLE(gpsp_config_file, g_gpsp_config);
        break;
    }
    FILE_CLOSE(gpsp_config_file);
    memcpy(gamepad_config_map, g_gpsp_config.gamepad_config_map, sizeof(g_gpsp_config.gamepad_config_map));
    return 0;
  }
  FILE_CLOSE(gpsp_config_file);
  return -1;
}

void button_up_wait()
{
  SceCtrlData ctrl_data;
  sceKernelDelayThread(10);

  while(sceCtrlPeekBufferPositive(&ctrl_data, 1), (((g_use_home == 1) ? (ctrl_data.Buttons | readHomeButton()) : (ctrl_data.Buttons)) & 0x1F3F9) != 0)
  {
    sceKernelDelayThread(10);
  }
}


u32 load_dircfg(char *file_name)  // TODO: rewrite more cleanly
{
  int loop;
  char current_line[256];
  char current_str[256];
  FILE *msg_file;
  char msg_path[MAX_PATH];

  path_printf(msg_path, sizeof(msg_path), "%s/%s", main_path, file_name);

  msg_file = fopen(msg_path, "r");

  if(msg_file)
  {
    loop = 0;
    while(fgets(current_line, 256, msg_file))
    {
      if(parse_line(current_line, current_str) != -1)
      {
        switch(loop)
        {
          case 0:
            if(opendir(current_str) != NULL)
              strcpy(g_default_rom_dir,current_str);
            else
            {
              g_default_rom_dir[0] = '\0';
              pspDebugScreenInit();
              printf("not open rom dir : %s\n",current_str);
              sceKernelDelayThread(500000*2);
              init_video();
              video_resolution(FRAME_MENU);
            }
            loop++;
            break;

          case 1:
            if(opendir(current_str) != NULL)
              strcpy(g_default_save_dir,current_str);
            else
            {
              g_default_save_dir[0] = '\0';
              pspDebugScreenInit();
              printf("not open save dir : %s\n",current_str);
              sceKernelDelayThread(500000*2);
              init_video();
              video_resolution(FRAME_MENU);
            }
            loop++;
            break;

          case 2:
            if(opendir(current_str) != NULL)
              strcpy(g_default_cfg_dir,current_str);
            else
            {
              g_default_cfg_dir[0] = '\0';
              pspDebugScreenInit();
              printf("not open cfg dir : %s\n",current_str);
              sceKernelDelayThread(500000*2);
              init_video();
              video_resolution(FRAME_MENU);
            }
            loop++;
            break;

          case 3:
            if(opendir(current_str) != NULL)
              strcpy(g_default_ss_dir,current_str);
            else
            {
              g_default_ss_dir[0] = '\0';
              pspDebugScreenInit();
              printf("not open screen shot dir : %s\n",current_str);
              sceKernelDelayThread(500000*2);
              init_video();
              video_resolution(FRAME_MENU);
            }
            loop++;
            break;

          case 4:
            if(opendir(current_str) != NULL)
              strcpy(g_default_cheat_dir,current_str);
            else
            {
              g_default_cheat_dir[0] = '\0';
              pspDebugScreenInit();
              printf("not open cheat dir : %s\n",current_str);
              sceKernelDelayThread(500000*2);
              init_video();
              video_resolution(FRAME_MENU);
            }
            loop++;
            break;
        }
      }
    }

    fclose(msg_file);
    if (loop == 5)
    {
      return 0;
    }
    else
    {
      return -1;
    }
  }
  fclose(msg_file);
  return -1;
}

u32 load_fontcfg(char *file_name)  // TODO: rewrite more cleanly
{
  int loop;
  char current_line[256];
  char current_str[256];
  FILE *msg_file;
  char msg_path[MAX_PATH];

  path_printf(msg_path, sizeof(msg_path), "%s/%s", main_path, file_name);

  m_font[0] = '\0';
  s_font[0] = '\0';

  msg_file = fopen(msg_path, "rb");

  if(msg_file)
  {
    loop = 0;
    while(fgets(current_line, 256, msg_file))
    {
      if(parse_line(current_line, current_str) != -1)
      {
        switch(loop)
        {
          case 0:
            strcpy(m_font, current_str);
            loop++;
            break;
          case 1:
            strcpy(s_font, current_str);
            loop++;
            break;
        }
      }
    }

    fclose(msg_file);
    if (loop > 0)
      return 0;
    else
      return -1;
  }
  fclose(msg_file);
  return -1;
}

u32 load_msgcfg(char *file_name)
{
  int loop;
  int next_line;
  char current_line[256];
  char current_str[256];
  FILE *msg_file;
  char msg_path[MAX_PATH];
  u32 offset;
  long file_size;

  path_printf(msg_path, sizeof(msg_path), "%s/%s", main_path, file_name);

  msg_file = fopen(msg_path, "rb");
  if(msg_file == NULL)
    return -1;

  /* The parsed strings never take more bytes than the file: each '!' line
     loses its '!' and line end, and every other line adds one NUL. */
  fseek(msg_file, 0, SEEK_END);
  file_size = ftell(msg_file);
  fseek(msg_file, 0, SEEK_SET);
  free(msg_data);
  msg_data = (file_size > 0) ? malloc(file_size + 1) : NULL;
  if(msg_data == NULL)
  {
    fclose(msg_file);
    return -1;
  }

  next_line = 0;
  offset = 0;
  loop = 0;
  while(fgets(current_line, 256, msg_file))
  {
    if(parse_line(current_line, current_str) != -1)
    {
      if(next_line == 0)
      {
        if(loop == MSG_END)
        {
          /* more messages than message.h knows */
          loop++;
          break;
        }
        msg[loop] = &msg_data[offset];
        next_line = 1;
        loop++;
      }
      strcpy(&msg_data[offset], current_str);
      offset = offset + strlen(current_str);  // offset points at the terminating NUL
    }
    else
    {
      next_line = 0;
      offset++;
    }
  }

  fclose(msg_file);
  return (loop == MSG_END) ? 0 : -1;
}

u32 load_font()
{
    return fbm_init(m_font,s_font);
}

void get_savestate_filename_noshot(u32 slot, char *name_buffer)
{
  char savestate_ext[16];

  sprintf(savestate_ext, "_%d.svs", (int)slot);
  change_ext(gamepak_filename, name_buffer, savestate_ext);
}

/*--------------------------------------------------------
  Recent games
  <cfg dir>/recent.txt lists the games played, newest first, one full
  path per line (UTF-8), at most RECENT_MAX. It is written when a game
  is left; the 4.0 library reads it.
--------------------------------------------------------*/
#define RECENT_MAX 30
#define RECENT_FILENAME "recent.txt"

static void update_recent_list(const char *game_path)
{
  static char lines[RECENT_MAX][MAX_PATH];
  char list_path[MAX_PATH];
  FILE *list_file;
  u32 count = 0, i;

  path_printf(list_path, sizeof(list_path), "%s/%s", g_default_cfg_dir, RECENT_FILENAME);

  list_file = fopen(list_path, "r");
  if(list_file)
  {
    while((count < RECENT_MAX) && fgets(lines[count], MAX_PATH, list_file))
    {
      lines[count][strcspn(lines[count], "\r\n")] = 0;
      if((lines[count][0] != 0) && strcasecmp(lines[count], game_path))
        count++;
    }
    fclose(list_file);
  }
  if(count == RECENT_MAX)
    count--;  // the oldest drops off

  list_file = fopen(list_path, "w");
  if(list_file == NULL)
    return;
  fprintf(list_file, "%s\n", game_path);
  for(i = 0; i < count; i++)
    fprintf(list_file, "%s\n", lines[i]);
  fclose(list_file);
}

// The player is leaving the running game: stamp it and move it to the
// top of the Recent list. The caller saves the game config afterwards.
void note_game_left(void)
{
  ScePspDateTime now;
  time_t now_t;

  if((gamepak_filename[0] == 0) || (gamepak_path[0] == 0))
    return;

  if((sceRtcGetCurrentClock(&now, 0) >= 0) && (sceRtcGetTime_t(&now, &now_t) >= 0))
    g_game_config.last_played = (u32)now_t;
  update_recent_list(gamepak_path);
}

/*--------------------------------------------------------
  Low battery
  Once a second while a game runs: on battery at BATTERY_SAVE_PERCENT or
  less, save the game into slot 10 once and say so. Charging or a level
  above it arms the save again.
--------------------------------------------------------*/
#define BATTERY_SAVE_PERCENT 4

void check_battery_save(void)
{
  static u32 frame = 0;
  static u32 armed = 1;
  int percent;
  u16 *screen;
  u32 saved;

  if(++frame < 60)
    return;
  frame = 0;

  if((gamepak_filename[0] == 0) || (scePowerIsBatteryExist() <= 0))
    return;
  percent = scePowerGetBatteryLifePercent();
  if(percent < 0)
    return;
  ui_game_battery(percent, scePowerIsBatteryCharging() <= 0);
  if((scePowerIsBatteryCharging() > 0) || (percent > BATTERY_SAVE_PERCENT))
  {
    armed = 1;
    return;
  }
  if(!armed)
    return;
  armed = 0;

  screen = copy_screen();  // the savestate's picture, before the menu mode
  if(screen == NULL)
    return;

  video_resolution(FRAME_MENU);
  clear_screen(COLOR_BG);
  saved = save_last_state(screen);
  free(screen);
  message_dialog(msg[saved ? MSG_BATTERY_LOW_SAVED : MSG_BATTERY_LOW_NOT_SAVED],
   msg[MSG_BATTERY_LOW_CONTINUE]);
  button_up_wait();  // the button that closed the message stays out of the game

  clear_screen(0);
  flip_screen();
  clear_screen(0);
  flip_screen();
  video_resolution(FRAME_GAME);
  real_frame_count = 0;
  virtual_frame_count = 0;
  pause_sound(0);
}

/*--------------------------------------------------------
  Save the per-game config file
--------------------------------------------------------*/
s32 save_game_config_file()
{
  char game_config_filename[MAX_FILE];
  char game_config_path[MAX_PATH];
  FILE_ID game_config_file;

  if(gamepak_filename[0] == 0) return -1;

  change_ext(gamepak_filename, game_config_filename, ".cfg");

  path_printf(game_config_path, sizeof(game_config_path), "%s/%s", g_default_cfg_dir, game_config_filename);

  if(g_game_config.use_default_gamepad_map == 0)
    memcpy(g_game_config.gamepad_config_map, gamepad_config_map, sizeof(g_game_config.gamepad_config_map));

  FILE_OPEN(game_config_file, game_config_path, WRITE);
  if(FILE_CHECK_VALID(game_config_file))
  {
    FILE_WRITE(game_config_file, (int *)GAME_CONFIG_HEADER, sizeof(u32));
    FILE_WRITE_VARIABLE(game_config_file, game_config_ver);
    FILE_WRITE_VARIABLE(game_config_file, g_game_config);
    FILE_CLOSE(game_config_file);
    return 0;
  }
  FILE_CLOSE(game_config_file);
  return -1;
}

/*--------------------------------------------------------
  Save the gpSP config file
--------------------------------------------------------*/
s32 save_config_file()
{
  char gpsp_config_path[MAX_PATH];
  FILE_ID gpsp_config_file;

  path_printf(gpsp_config_path, sizeof(gpsp_config_path), "%s/%s", main_path, GPSP_CONFIG_FILENAME);

  save_game_config_file();

  if(g_game_config.use_default_gamepad_map == 1)
    memcpy(g_gpsp_config.gamepad_config_map, gamepad_config_map, sizeof(g_gpsp_config.gamepad_config_map));

  FILE_OPEN(gpsp_config_file, gpsp_config_path, WRITE);
  if(FILE_CHECK_VALID(gpsp_config_file))
  {
    FILE_WRITE(gpsp_config_file, (int *)GPSP_CONFIG_HEADER, sizeof(u32));
    FILE_WRITE_VARIABLE(gpsp_config_file, gpsp_config_ver);
    FILE_WRITE_VARIABLE(gpsp_config_file, g_gpsp_config);
    FILE_CLOSE(gpsp_config_file);
    return 0;
  }
  FILE_CLOSE(gpsp_config_file);
  return -1;
}

static u32 parse_line(char *current_line, char *current_str)
{
  char *line_ptr;
  char *line_ptr_new;

  line_ptr = current_line;
  /* NULL or comment or other */
  if((current_line[0] == 0) || (current_line[0] == '#') || (current_line[0] != '!'))
    return -1;

  line_ptr++;

  line_ptr_new = strchr(line_ptr, '\r');
  while (line_ptr_new != NULL)
  {
    *line_ptr_new = '\n';
    line_ptr_new = strchr(line_ptr, '\r');
  }

  line_ptr_new = strchr(line_ptr, '\n');
  if (line_ptr_new == NULL)
    return -1;

  *line_ptr_new = 0;

  // "\n" to '\n'
  line_ptr_new = strstr(line_ptr, "\\n");
  while (line_ptr_new != NULL)
  {
    *line_ptr_new = '\n';
    memmove((line_ptr_new + 1), (line_ptr_new + 2), (strlen(line_ptr_new + 2) + 1));
    line_ptr_new = strstr(line_ptr_new, "\\n");
  }

  strcpy(current_str, line_ptr);
  return 0;
}

static void get_timestamp_string(char *buffer, u16 msg_id, u16 year, u16 mon, u16 day, u16 wday, u16 hour, u16 min, u16 sec, u32 msec)
{
  char *weekday_strings[] =
  {
    msg[MSG_WDAY_0], msg[MSG_WDAY_1], msg[MSG_WDAY_2], msg[MSG_WDAY_3],
    msg[MSG_WDAY_4], msg[MSG_WDAY_5], msg[MSG_WDAY_6], ""
  };

  // The b225 message files put the weekday after the date in the menu and
  // savestate formats, but keep it first in the screenshot file name formats
  // (MSG_SS_FMT_1/2). The argument order must match, or %s reads an integer.
  u32 weekday_first = (msg_id == MSG_SS_FMT_0);

  switch(date_format)
  {
    case PSP_SYSTEMPARAM_DATE_FORMAT_YYYYMMDD:
      sprintf(buffer, msg[msg_id    ], year, mon, day, weekday_strings[wday], hour, min, sec, msec / 1000);
      break;
    case PSP_SYSTEMPARAM_DATE_FORMAT_MMDDYYYY:
      if(weekday_first)
        sprintf(buffer, msg[msg_id + 1], weekday_strings[wday], mon, day, year, hour, min, sec, msec / 1000);
      else
        sprintf(buffer, msg[msg_id + 1], mon, day, year, weekday_strings[wday], hour, min, sec, msec / 1000);
      break;
    case PSP_SYSTEMPARAM_DATE_FORMAT_DDMMYYYY:
      if(weekday_first)
        sprintf(buffer, msg[msg_id + 2], weekday_strings[wday], day, mon, year, hour, min, sec, msec / 1000);
      else
        sprintf(buffer, msg[msg_id + 2], day, mon, year, weekday_strings[wday], hour, min, sec, msec / 1000);
      break;
  }
}

void save_ss_bmp(u16 *image)
{
  static unsigned char header[] ={ 'B',  'M',  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00,
                                   0x00, 0x00,  240, 0x00, 0x00, 0x00,  160, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

  char ss_filename[MAX_FILE];
  char timestamp[MAX_FILE];
  char save_ss_path[MAX_PATH];
  ScePspDateTime current_time;
  u8 *rgb_data = (u8 *)UNIVERSAL_VRAM_ADDR;
  u8 x,y;
  u16 col;
  u8 r,g,b;

  sceRtcGetCurrentClockLocalTime(&current_time);

  change_ext(gamepak_filename, ss_filename, "_");

  get_timestamp_string(timestamp, MSG_SS_FMT_0, current_time.year, current_time.month , current_time.day, 7,
    current_time.hour, current_time.minute, current_time.second, current_time.microsecond);

  path_printf(save_ss_path, sizeof(save_ss_path), "%s/%s%s.bmp", g_default_ss_dir, ss_filename, timestamp);

  for(y = 0; y < 160; y++)
  {
    for(x = 0; x < 240; x++)
    {
      col = image[x + y * 240];
      r = (col >> 10) & 0x1F;
      g = (col >> 5) & 0x1F;
      b = (col) & 0x1F;

      rgb_data[(159-y)*240*3+x*3+2] = b * 255 / 31;
      rgb_data[(159-y)*240*3+x*3+1] = g * 255 / 31;
      rgb_data[(159-y)*240*3+x*3+0] = r * 255 / 31;
    }
  }

    FILE *ss = fopen( save_ss_path, "wb" );
    if( ss == NULL ) return;

    fwrite( header, sizeof(header), 1, ss );
    fwrite( rgb_data, 240*160*3, 1, ss);
    fclose( ss );
}
