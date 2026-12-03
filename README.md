# OccasionDisplay
Scroller and occasion animation display on multiple 64x32 led segment displays using ESP32-S3 SuperMini

To upload use:
    pio run -t upload

To upload data files:
    pio run -t uploadfs

To convert fonts run:
    .\convert_fonts.cmd

To convert pngs to SDF atlasses:
    .\convert_sdf.cmd

#TODO:
    - Fix weather icons
    - Fix moon icons

    - More effects:
        Santa and sley
        Water/waves seen from side (with six axis could flow)
        Birthday flags
        Confetti
        Full screen weather
            Heavy rain and wind
            lightning
            Summerday (fields trees birds)
            Snow
            Hail
            Sunny light clouds
            Cloudy
            blooming flowers
            tree with buds/small leaves (spring)

    - More Scenes
        Sankt Hans (Bon fire, witch)
        Mortens Aften (Ducks)
        April fools ??
        Wedding days
        Aniverseries
        Is it friday?

    - Custom scenes where you can select one background effect (clearScreen, flames, wavesim, Bumpmap ) and up to 5 additional (other effects)



    

Done:
    - Figure out how we incorporate weather...
    - Full border
    - On the webUi make it so when selecting a scene to show the user should be able to configure the parameters (Scroll text(s), Scroll position and speed, Colors, Fonts, etc.)
    - Add moon cycly to weather icon (at night)
    - When not being able to connect to WIfi show QR code for the WIFi AP ESP32 provides..and the IP to connect to
    - Move x,y alignment into Effect.h and make enum to define magic numbers eg 0x7FF0 .. 0x7FFF for XPOS_CENTER, XPOS_1_QUART XPOS_3_QUART XPOS_RIGHT (width of display -1)
    - Golf player on grass standing on right side and flag and hole on the right side (tracman logo scrolling in background and countdown to beta)
    - Add CPU load debug info bar on right side of display (from bottom to top indicating how loaded the cpu is)
    - Fix snow piling up on the left side of the display
    - WebUi should get font list from enum in Effects.h
    - Move web templates out into filesystem
    - Add countdown argument to showtime so it will show days, hours, minutes and seconds to a specified date (no year)
    - Show size of display in webUI
    - Add a memory bar right next to the cpu bar add a bar that shows memory used vs total
    - Zolomicro missing lowercase
    - Allow calibrating panels individually
    - Add brightness aadjustment in debug
    - Fix "showing new years eve" when no date time
    - Add user configurable scenes (replace selectDateScene ) the details  specified
    - Daily/Weekly Reminders (weekend/bedtime)?
    - Christmas tree
    - Raycaster in full display width
    - 3D Christmaas tree (treeslice)
    - Seperate weather and temp effect
    - Saint Patrics (Shamrocks, gnome)
    - Easter (Eggs, bunny, easterlillies)
    - Add configuration for all of the effects (go thru all effects and add configuration params)
    - Use dual wifi mode and try connecting to wifi when valid ssid and pwd exists
    - Make wifi retry connect after fail every 30 secs if a valid ssid / pwd exists
    - Show events from calendar (eg google calendar)
    - Add debug config checkbox to blink with neopixel if cpu load is too high
    - Allow setting outline color for for Hearts and Bubbles 
    - Leaves in the wind (fall)
    - Stars warpspace
    - Add aurora
    - Add Voxelspace
    - Snow flakes scene