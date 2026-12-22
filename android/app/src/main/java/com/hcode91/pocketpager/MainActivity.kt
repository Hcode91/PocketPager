package com.hcode91.pocketpager

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.File

class MainActivity : Activity() {
    private lateinit var lcd: LcdView
    private lateinit var statusView: TextView
    private lateinit var logView: TextView
    private lateinit var logScroll: ScrollView
    private lateinit var logPanel: LinearLayout
    private var emulator: Emulator? = null
    private val ui = Handler(Looper.getMainLooper())
    private val logBuf = StringBuilder()

    /* Each pager model keeps its own OS and flash, so all four can be set up
     * side by side: files/pagers/<model>/os.bin and flash.bin. */
    private val prefs by lazy { getSharedPreferences("pagers", MODE_PRIVATE) }
    private var slot: String = ""
    private fun slotDir(m: String) = File(filesDir, "pagers/$m").apply { mkdirs() }
    private val osFile get() = File(slotDir(slot), "os.bin")
    private val flashFile get() = File(slotDir(slot), "flash.bin")
    private fun modelsSetUp() = MODELS.filter { File(filesDir, "pagers/$it/os.bin").exists() }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        buildUi()
        migrateOldFiles()
        open(intent?.getStringExtra(EXTRA_MODEL))
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        intent.getStringExtra(EXTRA_MODEL)?.let { if (it != slot) { emulator?.stop(); saveFlash(); open(it) } }
    }

    /** Opens a model's saved device, or the last one used, or the welcome text. */
    private fun open(want: String?) {
        val m = want?.takeIf { it in MODELS } ?: prefs.getString("last", null) ?: modelsSetUp().firstOrNull()
        if (m != null && File(filesDir, "pagers/$m/os.bin").exists()) {
            slot = m
            startEmulator(osFile.readBytes())
        } else {
            if (want != null) Toast.makeText(this, "The $want isn't set up yet: use Load Flash", Toast.LENGTH_LONG).show()
            showWelcome()
        }
    }

    /** Builds before per-model slots kept one os.bin and flash.bin. */
    private fun migrateOldFiles() {
        val os = File(filesDir, "os.bin"); val fl = File(filesDir, "flash.bin")
        if (!os.exists()) return
        try {
            val m = Emulator(os.readBytes()).let { e -> modelCode(e.modelName).also { e.destroy() } }
            os.renameTo(File(slotDir(m), "os.bin"))
            if (fl.exists()) fl.renameTo(File(slotDir(m), "flash.bin"))
            prefs.edit().putString("last", m).apply()
        } catch (e: Exception) { os.delete(); fl.delete() }
    }

    private fun modelCode(name: String) = name.filter { it.isDigit() }.ifEmpty { "957" }

    private fun pickModel() {
        val set = modelsSetUp()
        if (set.size < 2) {
            Toast.makeText(this, "Load a flash image for another model to switch between them", Toast.LENGTH_LONG).show()
            return
        }
        android.app.AlertDialog.Builder(this)
            .setTitle("Pager model")
            .setItems(set.map { "RIM $it" + if (it == slot) "  (current)" else "" }.toTypedArray()) { _, i ->
                if (set[i] != slot) { emulator?.stop(); saveFlash(); open(set[i]) }
            }.show()
    }

    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()

    private fun buildUi() {
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(0x1A, 0x1C, 0x20))
            setPadding(dp(8), dp(8), dp(8), dp(8))
        }

        val bar = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        bar.addView(toolButton("Load OS") { pickOs() }, weight())
        bar.addView(toolButton("Load Flash") { pickFlash() }, weight())
        bar.addView(toolButton("Model") { pickModel() }, weight())
        bar.addView(toolButton("Reset") { emulator?.resetRequested = true }, weight())
        bar.addView(toolButton("Log") { showLog(true) }, weight())
        root.addView(bar)
        root.addView(toolButton("Bold 9000 and Bold 9900 (BlackBerry OS 5 and 7)") {
            startActivity(Intent(this, BlackBerryActivity::class.java))
        })

        lcd = LcdView(this)
        root.addView(lcd, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(6) })

        statusView = TextView(this).apply {
            setTextColor(Color.rgb(0x9A, 0xA4, 0xB0))
            textSize = 11f
            typeface = Typeface.MONOSPACE
            setPadding(0, dp(4), 0, dp(4))
        }
        root.addView(statusView)

        // Trackwheel and escape
        val wheel = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        wheel.addView(key("ESC", Native.KEY_ESC), weight())
        wheel.addView(key("▲", Native.KEY_WHEEL_UP), weight())
        wheel.addView(key("● Click", Native.KEY_WHEEL_CLICK), weight(1.6f))
        wheel.addView(key("▼", Native.KEY_WHEEL_DOWN), weight())
        root.addView(wheel)

        // QWERTY thumb keyboard
        val rows = listOf("QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM")
        rows.forEachIndexed { i, r ->
            val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            if (i == 2) row.addView(key("ALT", Native.KEY_ALT), weight(1.4f))
            r.forEach { c -> row.addView(key(c.toString(), c.code), weight()) }
            if (i == 1) row.addView(key("⌫", 8), weight(1.2f))
            if (i == 2) row.addView(key("↵", 13), weight(1.4f))
            root.addView(row)
        }
        val last = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        last.addView(key("CAP", Native.KEY_CAP), weight(1.4f))
        last.addView(key("SPACE", ' '.code), weight(5f))
        last.addView(key("SHIFT", Native.KEY_SHIFT), weight(1.4f))
        root.addView(last)

        // Full-screen log overlay
        logView = TextView(this).apply {
            setTextColor(Color.rgb(0x7F, 0xD9, 0x8C))
            textSize = 10f
            typeface = Typeface.MONOSPACE
            setTextIsSelectable(true)
            setPadding(dp(8), dp(8), dp(8), dp(8))
        }
        logScroll = ScrollView(this).apply { addView(logView) }
        logPanel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.argb(0xF2, 0, 0, 0))
            visibility = View.GONE
            val top = LinearLayout(context).apply { orientation = LinearLayout.HORIZONTAL }
            top.addView(toolButton("Close log") { showLog(false) }, weight())
            top.addView(toolButton("Clear") { logBuf.setLength(0); logView.text = "" }, weight())
            addView(top)
            addView(logScroll, LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))
        }

        val frame = FrameLayout(this)
        frame.addView(ScrollView(this).apply { addView(root) })
        frame.addView(logPanel, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        setContentView(frame)
        ui.post(tick)
    }

    private fun weight(w: Float = 1f) =
        LinearLayout.LayoutParams(0, dp(42), w).apply { setMargins(dp(2), dp(2), dp(2), dp(2)) }

    private fun toolButton(text: String, onClick: () -> Unit) = Button(this).apply {
        this.text = text
        isAllCaps = false
        setOnClickListener { onClick() }
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun key(label: String, code: Int) = TextView(this).apply {
        text = label
        gravity = Gravity.CENTER
        setTextColor(Color.WHITE)
        textSize = if (label.length > 2) 11f else 15f
        background = GradientDrawable().apply {
            cornerRadius = dp(8).toFloat()
            setColor(Color.rgb(0x3A, 0x3F, 0x47))
        }
        setOnTouchListener { v, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    v.alpha = 0.6f
                    emulator?.key(code, true)
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    v.alpha = 1f
                    emulator?.key(code, false)
                }
            }
            true
        }
    }

    private val tick = object : Runnable {
        override fun run() {
            val emu = emulator
            if (emu != null) {
                statusView.text = "${emu.modelName} · " +
                    (if (emu.stopped) "STOPPED · " else "") + emu.status
            }
            val newLog = Native.drainLog()
            if (newLog.isNotEmpty()) {
                logBuf.append(newLog)
                if (logBuf.length > 60000) logBuf.delete(0, logBuf.length - 50000)
                logView.text = logBuf
                if (logPanel.visibility == View.VISIBLE)
                    logScroll.post { logScroll.fullScroll(View.FOCUS_DOWN) }
            }
            ui.postDelayed(this, 300)
        }
    }

    private fun showLog(show: Boolean) {
        logPanel.visibility = if (show) View.VISIBLE else View.GONE
        if (show) logScroll.post { logScroll.fullScroll(View.FOCUS_DOWN) }
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (logPanel.visibility == View.VISIBLE) showLog(false) else super.onBackPressed()
    }

    private fun showWelcome() {
        statusView.text = "Tap \"Load Flash\" and choose a PocketPager flash image (850, 857, 950 or 957) with the OS and apps installed, " +
            "or \"Load OS\" for a bare RIM OS image (PagerXXX.bin)."
    }

    private fun pick(req: Int) {
        val i = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
        }
        startActivityForResult(i, req)
    }

    private fun pickOs() = pick(REQ_OS)

    private fun pickFlash() = pick(REQ_FLASH)

    private fun saveFlash() {
        val data = emulator?.dirtyFlash() ?: return
        try {
            val tmp = File(filesDir, "flash.tmp")
            tmp.writeBytes(data)
            tmp.renameTo(flashFile)
        } catch (e: Exception) {
            Toast.makeText(this, "Could not save flash: ${e.message}", Toast.LENGTH_LONG).show()
        }
    }

    /**
     * A flash image made by Programmer already contains the OS it was made
     * with, so the emulator is rebuilt around that OS.
     */
    private fun osFromFlash(flash: ByteArray): ByteArray? {
        // Flash image starts at 0x03C00000; OS images end at 0x03FF0000.
        val end = 0x3F0000
        for (size in intArrayOf(0x50000, 0x40000)) {
            val start = end - size
            if ((flash[start].toInt() and 0xFF) == 0xFA && (flash[start + 1].toInt() and 0xFF) == 0xBA)
                return flash.copyOfRange(start, end)
        }
        return null
    }

    private fun importFlash(bytes: ByteArray) {
        if (bytes.size != Native.FLASH_SIZE) {
            Toast.makeText(this, "Not a PocketPager flash image (must be exactly 8 MB)",
                Toast.LENGTH_LONG).show()
            return
        }
        val os = osFromFlash(bytes)
        if (os == null) {
            Toast.makeText(this, "No OS found in this flash image", Toast.LENGTH_LONG).show()
            return
        }
        emulator?.stop(); saveFlash()
        if (startEmulator(os, bytes))
            Toast.makeText(this, "Loaded ${emulator?.modelName} flash", Toast.LENGTH_SHORT).show()
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (resultCode != RESULT_OK) return
        val uri = data?.data ?: return
        try {
            val bytes = contentResolver.openInputStream(uri)!!.use { it.readBytes() }
            when (requestCode) {
                REQ_OS -> {
                    // A new OS starts that model from a freshly formatted device.
                    emulator?.stop(); saveFlash()
                    startEmulator(bytes, fresh = true)
                }
                REQ_FLASH -> importFlash(bytes)
            }
        } catch (e: Exception) {
            Toast.makeText(this, "Could not read file: ${e.message}", Toast.LENGTH_LONG).show()
        }
    }

    /**
     * Starts the emulator for an OS image. Its model picks the slot: a new
     * flash image (or a fresh device) is saved there, otherwise the slot's
     * saved flash is loaded.
     */
    private fun startEmulator(bytes: ByteArray, flash: ByteArray? = null, fresh: Boolean = false): Boolean {
        emulator?.destroy()
        emulator = null
        return try {
            val emu = Emulator(bytes)
            emu.onFrame = { lcd.postInvalidate() }
            slot = modelCode(emu.modelName)
            prefs.edit().putString("last", slot).apply()
            if (osFile.readBytesOrNull()?.contentEquals(bytes) != true) osFile.writeBytes(bytes)
            when {
                flash != null -> { emu.loadFlash(flash); flashFile.writeBytes(flash) }
                fresh -> flashFile.delete()
                flashFile.length() == Native.FLASH_SIZE.toLong() -> emu.loadFlash(flashFile.readBytes())
            }
            emulator = emu
            lcd.emulator = emu
            emu.start()
            true
        } catch (e: Exception) {
            Toast.makeText(this, e.message ?: "Not a valid OS image", Toast.LENGTH_LONG).show()
            false
        }
    }

    override fun onPause() {
        super.onPause()
        emulator?.stop()
        saveFlash()
    }

    override fun onResume() {
        super.onResume()
        emulator?.start()
    }

    override fun onDestroy() {
        ui.removeCallbacks(tick)
        emulator?.destroy()
        emulator = null
        super.onDestroy()
    }

    companion object {
        const val EXTRA_MODEL = "model"
        val MODELS = listOf("850", "857", "950", "957")
        private const val REQ_OS = 1
        private const val REQ_FLASH = 2
    }
}

private fun File.readBytesOrNull(): ByteArray? = if (exists()) readBytes() else null
