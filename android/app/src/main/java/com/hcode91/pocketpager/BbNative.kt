package com.hcode91.pocketpager

/** The BlackBerry OS family: RIM's own Java OS on our VM (core/bbos). */
object BbNative {
    init {
        System.loadLibrary("bbos")
    }

    // key actions
    const val PRESS = 0
    const val DOWN = 1
    const val UP = 2
    const val REPEAT = 3

    // key codes besides plain characters
    const val KEY_ESCAPE = 27
    const val KEY_ENTER = 10
    const val KEY_BACKSPACE = 8
    const val KEY_SEND = 0x1011
    const val KEY_END = 0x1012
    const val KEY_MENU = 0x1002

    /** "ok:N" with the module count, or "error:message". [laterOs] accepts the
     *  installers of OS 6 and 7, which only the Bold 9900 runs. */
    @JvmStatic external fun importInstaller(exe: String, outDir: String, tmpDir: String, laterOs: Boolean): String
    @JvmStatic external fun importProgress(): String
    @JvmStatic external fun importModules(path: String, outDir: String): String

    /** Which handheld to be, before [start]: 0 the Bold 9000, 1 the Bold 9900. */
    @JvmStatic external fun setDevice(id: Int)
    /** Boots the OS from a folder of modules; returns an error message or null. */
    @JvmStatic external fun start(dir: String): String?
    /** Runs up to [ms] milliseconds: 1 when idle, 0 when busy, -1 when stopped. */
    @JvmStatic external fun run(ms: Int): Int
    @JvmStatic external fun booted(): Boolean
    @JvmStatic external fun status(): String
    /** Copies the screen (the device's size); returns its frame counter. */
    @JvmStatic external fun render(pixels: IntArray): Int

    @JvmStatic external fun launch(module: String): Int
    @JvmStatic external fun foreground(module: String): Int
    @JvmStatic external fun pidOf(module: String): Int

    @JvmStatic external fun key(ch: Int, action: Int, status: Int)
    @JvmStatic external fun trackball(dx: Int, dy: Int)
    @JvmStatic external fun click(down: Boolean)
    /** The SoundFont (.sf2) MIDI music is played with, before [start]; "" for none. */
    @JvmStatic external fun setSoundFont(path: String)
    /** Fills [frames] frames of 44.1 kHz stereo (two shorts each); 0 when all silence. */
    @JvmStatic external fun audio(out: ShortArray, frames: Int): Int
    /** Accelerometer reading in RIM's units (1000 is 1 g): lying face up is
     *  (0, 0, -1000), left edge down is +x, top edge up is -y. Safe from any thread. */
    @JvmStatic external fun tilt(x: Int, y: Int, z: Int)
    /** Touchscreen: action 0 down, 1 move, 2 up; x/y in screen pixels. */
    @JvmStatic external fun touch(action: Int, x: Int, y: Int)

    /** Save states: null when it worked, otherwise a message for the user. */
    @JvmStatic external fun saveState(path: String): String?
    @JvmStatic external fun loadState(path: String): String?
}
