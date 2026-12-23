package com.hcode91.pocketpager

import android.graphics.Bitmap
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.os.SystemClock

/**
 * Runs the BlackBerry OS on a background thread. Every call into the VM
 * goes through [lock], so input from the UI thread lands between slices.
 */
class BbMachine(private val osDir: String, private val device: Int, val width: Int, val height: Int,
                private val soundFont: String = "") {
    val lock = Object()
    val bitmap: Bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
    private val pixels = IntArray(width * height)
    private var lastFrame = -1
    private var thread: Thread? = null
    @Volatile private var running = false
    @Volatile var stopped = false
        private set
    @Volatile var status = "Starting the OS…"
        private set
    @Volatile var booted = false
        private set

    /** Called (on the VM thread) when the screen changed. */
    var onFrame: (() -> Unit)? = null
    /** Called (on the VM thread) once the OS has finished booting. */
    var onBooted: (() -> Unit)? = null

    private var pendingLaunch: String? = null
    private var launchStep = 0
    private var launchAt = 0L
    private var launchStart = 0L
    var launchState = ""
        private set

    fun start(): String? {
        val err = synchronized(lock) {
            BbNative.setDevice(device)
            BbNative.setSoundFont(soundFont)
            BbNative.start(osDir)
        }
        if (err != null) return err
        resume()
        return null
    }

    fun resume() {
        if (running || stopped) return
        running = true
        thread = Thread({ loop() }, "bbos").apply { priority = Thread.MAX_PRIORITY - 1; start() }
    }

    fun pause() {
        running = false
        thread?.join(500)
        thread = null
    }

    /** Starts an application module once the OS is up and brings it to the front. */
    fun launch(module: String) {
        synchronized(lock) {
            pendingLaunch = module
            launchStep = 0
            launchState = "Waiting for the OS…"
        }
    }

    // ---- sound ---------------------------------------------------------------
    // The VM thread makes the handheld's sound itself, a little ahead of what is
    // playing: each pass tops the track up to about 90 ms queued.

    private val rate = 44100
    private val ahead = rate * 90 / 1000
    private val pcm = ShortArray(4096 * 2)
    private var track: AudioTrack? = null
    private var written = 0L
    private var quiet = 0

    private fun openTrack(): AudioTrack? = try {
        val min = AudioTrack.getMinBufferSize(rate, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT)
        AudioTrack.Builder()
            .setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setAudioFormat(AudioFormat.Builder().setSampleRate(rate).setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setBufferSizeInBytes(maxOf(min, rate * 4 / 4))   // a quarter of a second
            .setTransferMode(AudioTrack.MODE_STREAM)
            .build().also { it.play(); written = 0 }
    } catch (e: Exception) { null }

    /** Called with [lock] held, after each slice of the VM. */
    private fun pumpAudio() {
        if (!booted) return
        val t = track ?: openTrack()?.also { track = it } ?: return
        val queued = (written - (t.playbackHeadPosition.toLong() and 0xffffffffL)).coerceAtLeast(0)
        var want = (ahead - queued).toInt().coerceAtMost(4096)
        if (want < 256) return
        val any = BbNative.audio(pcm, want)
        // nothing playing: after half a second of silence stop feeding the track
        quiet = if (any != 0) 0 else quiet + want
        if (quiet > rate / 2) return
        val n = t.write(pcm, 0, want * 2, AudioTrack.WRITE_NON_BLOCKING)
        if (n > 0) written += n / 2
    }

    private fun closeTrack() {
        track?.let { try { it.pause(); it.flush(); it.release() } catch (e: Exception) {} }
        track = null
    }

    private fun loop() {
        var lastStatus = 0L
        while (running) {
            val rc: Int
            synchronized(lock) {
                rc = BbNative.run(12)
                if (!booted && BbNative.booted()) {
                    booted = true
                    onBooted?.invoke()
                }
                stepLaunch()
                pumpAudio()
                val f = BbNative.render(pixels)
                if (f != lastFrame) {
                    lastFrame = f
                    synchronized(bitmap) { bitmap.setPixels(pixels, 0, width, 0, 0, width, height) }
                    onFrame?.invoke()
                }
            }
            val now = SystemClock.uptimeMillis()
            if (now - lastStatus > 500) {
                lastStatus = now
                status = synchronized(lock) { BbNative.status() }
            }
            if (rc < 0) {
                stopped = true
                running = false
                status = synchronized(lock) { BbNative.status() }
                break
            }
            if (rc == 1) SystemClock.sleep(4)
        }
        closeTrack()
    }

    /** launch → wait for the process → ask the OS to bring it forward */
    private fun stepLaunch() {
        val m = pendingLaunch ?: return
        if (!booted) return
        val now = SystemClock.uptimeMillis()
        when (launchStep) {
            0 -> {
                BbNative.launch(m)
                launchStep = 1
                launchAt = now
                launchStart = now
                launchState = "Starting $m…"
            }
            1 -> if (now - launchAt > 600) {
                if (BbNative.pidOf(m) >= 0 && BbNative.foreground(m) >= 0) {
                    pendingLaunch = null
                    launchState = ""
                } else if (now - launchStart > 15000) {
                    pendingLaunch = null
                    launchState = "$m did not start"
                } else launchAt = now - 300   // try again shortly
            }
        }
    }

    // ---- save states --------------------------------------------------------

    /** Saves the whole device; null when it worked, else a message. */
    fun saveState(path: String): String? = synchronized(lock) {
        if (!booted) return "Wait until the OS has started"
        BbNative.saveState(path)
    }

    /** Replaces the running device with a saved one; null when it worked. */
    fun loadState(path: String): String? = synchronized(lock) {
        val err = BbNative.loadState(path)
        if (err == null) {
            booted = BbNative.booted()
            pendingLaunch = null
            launchState = ""
            lastFrame = -1
        }
        err
    }

    // ---- input ------------------------------------------------------------

    fun key(ch: Int, action: Int, status: Int = 0) = synchronized(lock) { BbNative.key(ch, action, status) }
    fun trackball(dx: Int, dy: Int) = synchronized(lock) { BbNative.trackball(dx, dy) }
    fun click(down: Boolean) = synchronized(lock) { BbNative.click(down) }
    fun touch(action: Int, x: Int, y: Int) = synchronized(lock) { BbNative.touch(action, x, y) }
}
