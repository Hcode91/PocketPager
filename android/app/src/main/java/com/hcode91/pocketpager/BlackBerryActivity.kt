package com.hcode91.pocketpager

import android.annotation.SuppressLint
import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.hardware.Sensor
import android.hardware.SensorEvent
import android.hardware.SensorEventListener
import android.hardware.SensorManager
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.Process
import android.view.Gravity
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.File

/**
 * The BlackBerry OS family: the Bold 9000's OS 5.0 and the Bold 9900's OS 7.1,
 * each imported from RIM's own Windows installer, running on our VM. Runs in
 * its own process (":bbos") so leaving it and coming back boots a fresh device;
 * changing handheld restarts that process too.
 */
class BlackBerryActivity : Activity() {
    private val ui = Handler(Looper.getMainLooper())
    private val prefs by lazy { getSharedPreferences("bbos", MODE_PRIVATE) }

    /**
     * A handheld: its own OS folder, games and saves. [key] is the suffix of
     * its folders and settings; the Bold 9000 keeps the plain names it had
     * before there was a second one.
     */
    private class Device(val id: Int, val name: String, val os: String, val key: String, val w: Int, val h: Int,
                         val laterOs: Boolean, val installer: String)
    private val devices = listOf(
        Device(0, "Bold 9000", "OS 5.0", "", 480, 320, false,
            "the 130 MB \"9000M_PBr5.0.0_…_Wind.exe\""),
        Device(1, "Bold 9900", "OS 7.1", "99", 640, 480, true,
            "the OS 7.1 one for the 9900, about 270 MB"),
    )
    private lateinit var dev: Device
    private val osDir get() = osDirOf(dev)
    private fun osDirOf(d: Device) = File(filesDir, "bbos/os${d.key}")
    private val appsKey get() = "apps${dev.key}"
    private var machine: BbMachine? = null
    private var screen: BbScreenView? = null
    private var statusLine: TextView? = null
    private var running = false
    private var shift = false
    private var alt = false
    private val caps = mutableMapOf<String, KeyCap>()

    /** Games that come with the OS, shown when their module is present. */
    private val builtIn = listOf(
        "BrickBreaker" to "net_rim_device_apps_games_brickbreaker",
        "Word Mole" to "net_rim_device_apps_games_wordmole",
        "Klondike" to "Klondike_v46_480x320",
        "Sudoku" to "Sudoku_v46_480x320",
    )

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        // a launch request without a game is for the pagers
        // a launch request without a game, or naming a pager model, is for the pagers
        val gid = intent?.getStringExtra("game_id")?.trim().orEmpty().removePrefix("RIM ").removePrefix("rim ")
        if (intent?.action == POCKET_LAUNCH && (gid.isEmpty() || gid in MainActivity.MODELS)) {
            startActivity(Intent(this, MainActivity::class.java).apply {
                if (gid.isNotEmpty()) putExtra(MainActivity.EXTRA_MODEL, gid)
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP)
            })
            finish()
            return
        }
        dev = devices.firstOrNull { it.id == prefs.getInt("device", 0) } ?: devices[0]
        // a game asked for by name decides the handheld: the one that has it
        val want = intent?.getStringExtra("game_id")
        if (want != null && findModule(want) == null)
            devices.firstOrNull { it !== dev && findModule(want, it) != null }?.let {
                dev = it
                prefs.edit().putInt("device", it.id).commit()
            }
        if (!osInstalled()) showImport() else {
            bootMachine()
            val m = want?.let { findModule(it) }
            if (m != null) play(m.first, m.second) else showLibrary()
        }
    }

    private fun osInstalled() = File(osDir, "net_rim_cldc.cod").exists()
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()
    private fun dpf(v: Float) = v * resources.displayMetrics.density

    // ---- the library ------------------------------------------------------

    private fun apps(d: Device = dev): List<Pair<String, String>> {
        val dir = osDirOf(d)
        val list = builtIn.filter { File(dir, it.second + ".cod").exists() }.toMutableList()
        prefs.getStringSet("apps${d.key}", emptySet())!!.sorted().forEach { e ->
            val (label, module) = e.split('\t').let { if (it.size == 2) it[0] to it[1] else it[0] to it[0] }
            if (File(dir, "$module.cod").exists() && list.none { it.second == module }) list.add(label to module)
        }
        return list
    }

    private fun norm(s: String) = s.lowercase().filter { it.isLetterOrDigit() }
    private fun findModule(id: String, d: Device = dev): Pair<String, String>? {
        val n = norm(id)
        if (n.isEmpty()) return null
        val list = apps(d)
        return list.firstOrNull { norm(it.first) == n || norm(it.second) == n }
            ?: list.firstOrNull { norm(it.second).contains(n) || norm(it.first).contains(n) }
    }

    /**
     * The instruments MIDI music is played with: the bundled SoundFont, copied out
     * of the APK once because the core reads it as a file. "" if that fails (the
     * music is then silent).
     */
    private fun soundFont(): String = try {
        val f = File(filesDir, "bbos/$SOUNDFONT")
        if (!f.exists()) {
            f.parentFile?.mkdirs()
            val tmp = File(f.path + ".new")
            assets.open(SOUNDFONT).use { inp -> tmp.outputStream().use { inp.copyTo(it, 1 shl 16) } }
            if (!tmp.renameTo(f)) throw java.io.IOException("rename")
        }
        f.path
    } catch (e: Exception) { "" }

    /** Becomes the other handheld: a different OS, so a fresh process. */
    private fun switchTo(d: Device, game: String? = null) {
        prefs.edit().putInt("device", d.id).commit()
        restart(game)
    }

    private fun page(title: String): LinearLayout {
        running = false
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(0x14, 0x16, 0x1A))
            setPadding(dp(16), dp(16), dp(16), dp(16))
        }
        root.addView(TextView(this).apply {
            text = title
            textSize = 22f
            setTextColor(Color.WHITE)
            typeface = Typeface.DEFAULT_BOLD
            setPadding(0, 0, 0, dp(10))
        })
        setContentView(ScrollView(this).apply { addView(root) })
        return root
    }

    private fun note(root: LinearLayout, text: String) = TextView(this).apply {
        this.text = text
        textSize = 14f
        setTextColor(Color.rgb(0xB0, 0xB8, 0xC4))
        setPadding(0, dp(4), 0, dp(10))
        root.addView(this)
    }

    private fun button(root: ViewGroup, text: String, onClick: () -> Unit) = Button(this).apply {
        this.text = text
        isAllCaps = false
        setOnClickListener { onClick() }
        root.addView(this, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(4) })
    }

    private fun showLibrary() {
        val root = page("${dev.name} · ${dev.os}")
        statusLine = note(root, machine?.status ?: "")
        val list = apps()
        if (list.isEmpty()) note(root, "No games found. Add some with \"Add apps\".")
        list.forEach { (label, module) ->
            button(root, "▶  $label") { play(label, module) }
        }
        note(root, "")
        if ((1..SLOTS).any { slotFile(it).exists() }) button(root, "Load a save…") { pickSlot(false, null) }
        button(root, "Add apps (.cod or .zip)") { pick(REQ_APPS) }
        button(root, "Re-import the OS installer") { pick(REQ_OS) }
        otherDeviceButtons(root)
        button(root, "Back to the RIM pagers") {
            startActivity(Intent(this, MainActivity::class.java))
            finish()
        }
        ui.post(statusTick)
    }

    private fun otherDeviceButtons(root: LinearLayout) {
        devices.filter { it !== dev }.forEach { d -> button(root, "Switch to the ${d.name} (${d.os})") { switchTo(d) } }
    }

    private val statusTick = object : Runnable {
        override fun run() {
            val m = machine ?: return
            val s = if (m.launchState.isNotEmpty()) m.launchState else m.status
            statusLine?.text = if (m.stopped) "Stopped · $s" else if (!m.booted) "Starting the OS… $s" else s
            ui.postDelayed(this, 400)
        }
    }

    // ---- save states ------------------------------------------------------

    private val statesDir by lazy { File(filesDir, "bbos/states${dev.key}").apply { mkdirs() } }
    private fun slotKey(n: Int) = "slot$n${dev.key}"
    private fun slotFile(n: Int) = File(statesDir, "slot$n.bbsnap")
    private fun slotLabel(n: Int): String {
        val f = slotFile(n)
        if (!f.exists()) return "Slot $n · empty"
        val game = prefs.getString(slotKey(n), null) ?: "Saved"
        val time = java.text.SimpleDateFormat("d MMM HH:mm", java.util.Locale.getDefault()).format(java.util.Date(f.lastModified()))
        return "Slot $n · $game · $time"
    }

    /** Save to or load from one of the slots. `game` names what is playing. */
    private fun pickSlot(save: Boolean, game: String?) {
        val slots = (1..SLOTS).filter { save || slotFile(it).exists() }
        if (slots.isEmpty()) { Toast.makeText(this, "No saves yet", Toast.LENGTH_SHORT).show(); return }
        AlertDialog.Builder(this)
            .setTitle(if (save) "Save to…" else "Load…")
            .setItems(slots.map { slotLabel(it) }.toTypedArray()) { _, i ->
                val n = slots[i]
                if (save) saveSlot(n, game) else loadSlot(n)
            }
            .show()
    }

    private fun saveSlot(n: Int, game: String?) {
        val m = machine ?: return
        val first = !File(statesDir, "base.bbsnap").exists()
        Toast.makeText(this, if (first) "Saving… (the first save also stores the OS, so it takes longer)" else "Saving…", Toast.LENGTH_SHORT).show()
        Thread {
            val err = m.saveState(slotFile(n).path)
            ui.post {
                if (err == null) {
                    prefs.edit().putString(slotKey(n), game ?: "Saved").commit()
                    Toast.makeText(this, "Saved to slot $n", Toast.LENGTH_SHORT).show()
                } else Toast.makeText(this, "Couldn't save: $err", Toast.LENGTH_LONG).show()
            }
        }.start()
    }

    private fun loadSlot(n: Int) {
        val m = machine ?: return
        val game = prefs.getString(slotKey(n), null) ?: "Saved game"
        Toast.makeText(this, "Loading…", Toast.LENGTH_SHORT).show()
        Thread {
            val err = m.loadState(slotFile(n).path)
            ui.post {
                when {
                    err == null -> showDevice(game)
                    err.contains("must restart") -> {
                        Toast.makeText(this, "Couldn't load: $err", Toast.LENGTH_LONG).show()
                        restart()
                    }
                    else -> Toast.makeText(this, "Couldn't load: $err", Toast.LENGTH_LONG).show()
                }
            }
        }.start()
    }

    // ---- importing --------------------------------------------------------

    private fun showImport(msg: String? = null) {
        val root = page("${dev.name} · ${dev.os}")
        note(root, "This runs RIM's own handheld OS. Import it from RIM's Windows installer for the ${dev.name} " +
            "(${dev.installer}). The modules are unpacked into the app; the installer itself is not kept.")
        if (dev.laterOs) note(root, "The ${dev.name} is new here: its touchscreen and 3D games (OpenGL ES) run, " +
            "drawn in software, and it has no sound yet.")
        if (msg != null) note(root, msg).setTextColor(Color.rgb(0xFF, 0x9A, 0x8A))
        button(root, "Import OS installer (.exe)") { pick(REQ_OS) }
        otherDeviceButtons(root)
        button(root, "Back to the RIM pagers") {
            startActivity(Intent(this, MainActivity::class.java))
            finish()
        }
    }

    private fun pick(req: Int) {
        startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            if (req == REQ_APPS) putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
        }, req)
    }

    @Deprecated("Deprecated in Java")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (resultCode != RESULT_OK || data == null) return
        when (requestCode) {
            REQ_OS -> data.data?.let { importOs(it) }
            REQ_APPS -> {
                val uris = mutableListOf<Uri>()
                data.clipData?.let { c -> for (i in 0 until c.itemCount) uris.add(c.getItemAt(i).uri) }
                if (uris.isEmpty()) data.data?.let { uris.add(it) }
                if (uris.isNotEmpty()) importApps(uris)
            }
        }
    }

    private fun copyToCache(uri: Uri, name: String): File {
        val f = File(cacheDir, name)
        contentResolver.openInputStream(uri)!!.use { inp -> f.outputStream().use { inp.copyTo(it, 1 shl 20) } }
        return f
    }

    private fun importOs(uri: Uri) {
        val root = page("Importing the OS")
        val progress = note(root, "Copying the installer…")
        Thread {
            var result: String
            try {
                val exe = copyToCache(uri, "installer.exe")
                val tmp = File(filesDir, "bbos/os${dev.key}.new").apply { deleteRecursively(); mkdirs() }
                val poll = object : Runnable {
                    override fun run() { progress.text = BbNative.importProgress(); ui.postDelayed(this, 300) }
                }
                ui.post(poll)
                result = BbNative.importInstaller(exe.path, tmp.path, cacheDir.path, dev.laterOs)
                ui.removeCallbacks(poll)
                exe.delete()
                if (result.startsWith("ok:")) {
                    osDir.deleteRecursively()
                    if (!tmp.renameTo(osDir)) result = "error:could not move the modules into place"
                } else tmp.deleteRecursively()
            } catch (e: Exception) {
                result = "error:${e.message}"
            }
            ui.post {
                if (result.startsWith("ok:")) {
                    Toast.makeText(this, "Imported ${result.substring(3)} modules", Toast.LENGTH_LONG).show()
                    restart()
                } else showImport("Import failed: ${result.removePrefix("error:")}")
            }
        }.start()
    }

    /**
     * Adds a game from a .zip of .cod files, or from .cod files picked
     * together. The game's own module (the one without a "-N" suffix) is
     * found from the files themselves.
     */
    private fun importApps(uris: List<Uri>) {
        Toast.makeText(this, "Adding…", Toast.LENGTH_SHORT).show()
        Thread {
            val found = linkedSetOf<String>()
            var error: String? = null
            var modules = 0
            for ((i, uri) in uris.withIndex()) {
                val result = try {
                    val f = copyToCache(uri, "app$i.bin")
                    BbNative.importModules(f.path, osDir.path).also { f.delete() }
                } catch (e: Exception) { "error:${e.message}" }
                if (result.startsWith("ok:")) {
                    val parts = result.split(':', limit = 3)
                    modules += parts.getOrNull(1)?.toIntOrNull() ?: 0
                    parts.getOrNull(2)?.split(',')?.filter { it.isNotBlank() }?.let { found.addAll(it) }
                } else if (error == null) error = result.removePrefix("error:")
            }
            val apps = found.toList()
            ui.post {
                when {
                    modules == 0 -> Toast.makeText(this, error ?: "No BlackBerry modules (.cod) found", Toast.LENGTH_LONG).show()
                    apps.isEmpty() -> Toast.makeText(this,
                        "Added $modules modules, but not the game's main one. Pick the whole .zip, or all its .cod files " +
                            "(including the one without a -number).", Toast.LENGTH_LONG).show()
                    apps.size == 1 -> addApp(apps[0])
                    else -> AlertDialog.Builder(this)
                        .setTitle("Which one is the game?")
                        .setItems(apps.toTypedArray()) { _, k -> addApp(apps[k]) }
                        .show()
                }
            }
        }.start()
    }

    private fun addApp(module: String) {
        val set = prefs.getStringSet(appsKey, emptySet())!!.filter { !it.endsWith("\t$module") }.toMutableSet()
        set.add("${prettyName(module)}\t$module")
        // commit (not apply): the process restarts straight after
        prefs.edit().putStringSet(appsKey, set).commit()
        Toast.makeText(this, "Added ${prettyName(module)}. Restarting the OS…", Toast.LENGTH_SHORT).show()
        restart()
    }

    /** "Assassin_sCreed2_Blackberry9000_EN_IGP_EU_222" -> "Assassin sCreed2" */
    private fun prettyName(module: String): String {
        val cut = module.split('_').takeWhile { p ->
            !p.lowercase().startsWith("blackberry") && !Regex("v?\\d{2,}.*|\\d+x\\d+|[A-Z]{2}").matches(p)
        }
        return cut.joinToString(" ").ifBlank { module }
    }

    /** New modules or a new OS need a fresh boot: restart this process. */
    private fun restart(game: String? = null) {
        startActivity(Intent(this, BlackBerryActivity::class.java).apply { if (game != null) putExtra("game_id", game) })
        finish()
        Process.killProcess(Process.myPid())
    }

    // ---- running ----------------------------------------------------------

    private fun bootMachine() {
        if (machine != null) return
        val m = BbMachine(osDir.path, dev.id, dev.w, dev.h, soundFont())
        m.onFrame = { screen?.postInvalidate() }
        val err = m.start()
        if (err != null) { showImport("The OS could not start: $err"); return }
        machine = m
    }

    private fun play(label: String, module: String) {
        val m = machine ?: return
        m.launch(module)
        showDevice(label)
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun showDevice(label: String) {
        val m = machine ?: return
        running = true
        caps.clear()
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            background = GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                intArrayOf(Color.rgb(0x2A, 0x2C, 0x30), Color.rgb(0x0E, 0x0F, 0x11)))
            setPadding(dp(10), dp(10), dp(10), dp(6))
        }
        val bar = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL }
        statusLine = TextView(this).apply { textSize = 11f; setTextColor(Color.rgb(0x9A, 0xA4, 0xB0)); text = label }
        bar.addView(statusLine, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        for ((t, act) in listOf("Save" to { pickSlot(true, label) }, "Load" to { pickSlot(false, label) }, "Games" to { showLibrary() })) {
            bar.addView(Button(this).apply {
                text = t; isAllCaps = false; textSize = 12f
                setOnClickListener { act() }
            })
        }
        root.addView(bar)

        screen = BbScreenView(this).apply { machine = m }
        val bezel = FrameLayout(this).apply {
            setPadding(dp(6), dp(6), dp(6), dp(6))
            background = GradientDrawable().apply { cornerRadius = dpf(10f); setColor(Color.BLACK) }
            addView(screen)
        }
        root.addView(bezel)

        // Send · Menu · trackball · Escape · End
        val nav = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL; gravity = Gravity.CENTER_VERTICAL }
        nav.addView(navKey("📞", Color.rgb(0x2E, 0x8B, 0x57), BbNative.KEY_SEND), LinearLayout.LayoutParams(0, dp(54), 1f))
        nav.addView(navKey("☰", Color.rgb(0x3A, 0x3D, 0x44), BbNative.KEY_MENU), LinearLayout.LayoutParams(0, dp(54), 1f))
        val ball = TrackballView(this, dpf(14f)).apply {
            onRoll = { dx, dy -> m.trackball(dx, dy) }
            onClick = { d -> m.click(d) }
        }
        nav.addView(ball, LinearLayout.LayoutParams(0, dp(92), 1.3f))
        nav.addView(navKey("⤺", Color.rgb(0x3A, 0x3D, 0x44), BbNative.KEY_ESCAPE), LinearLayout.LayoutParams(0, dp(54), 1f))
        nav.addView(navKey("⏻", Color.rgb(0xA8, 0x32, 0x32), BbNative.KEY_END), LinearLayout.LayoutParams(0, dp(54), 1f))
        root.addView(nav, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(8); bottomMargin = dp(6) })

        // the QWERTY keyboard, with the Bold's number and symbol keys on Alt
        val rows = listOf(
            listOf("q#", "w1", "e2", "r3", "t(", "y)", "u_", "i-", "o\"", "p@"),
            listOf("a*", "s4", "d5", "f6", "g/", "h:", "j;", "k'", "l?", "⌫"),
            listOf("ALT", "z7", "x8", "c9", "v?", "b!", "n,", "m.", "$", "↵"),
            listOf("⇧", "0", "SPACE", ".", "⇧"),
        )
        for (r in rows) {
            val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
            for (k in r) {
                val w = when (k) { "SPACE" -> 4.4f; "⇧", "ALT", "↵", "⌫" -> 1.15f; else -> 1f }
                row.addView(keyCap(k), LinearLayout.LayoutParams(0, dp(46), w))
            }
            root.addView(row)
        }
        setContentView(root)
        ui.removeCallbacks(statusTick)
        ui.post(statusTick)
    }

    @SuppressLint("ClickableViewAccessibility")
    private fun navKey(label: String, color: Int, code: Int) = TextView(this).apply {
        text = label
        gravity = Gravity.CENTER
        textSize = 20f
        setTextColor(Color.WHITE)
        background = GradientDrawable().apply { cornerRadius = dpf(14f); setColor(color) }
        setOnTouchListener { v, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { v.alpha = 0.6f; machine?.key(code, BbNative.DOWN) }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { v.alpha = 1f; machine?.key(code, BbNative.UP) }
            }
            true
        }
    }.also { (it.layoutParams as? ViewGroup.MarginLayoutParams)?.setMargins(dp(3), 0, dp(3), 0) }

    @SuppressLint("ClickableViewAccessibility")
    private fun keyCap(spec: String): KeyCap {
        val special = spec in setOf("ALT", "⌫", "↵", "⇧", "SPACE")
        val label = if (special || spec.length == 1) spec else spec.substring(0, 1).uppercase()
        val altCh = if (!special && spec.length == 2) spec.substring(1) else ""
        val cap = KeyCap(this, label, altCh, special)
        caps[spec] = cap
        cap.setOnTouchListener { _, e ->
            when (e.actionMasked) {
                MotionEvent.ACTION_DOWN -> { cap.down = true; press(spec, BbNative.DOWN) }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> { cap.down = false; press(spec, BbNative.UP) }
            }
            true
        }
        return cap
    }

    /** One on-screen key; Shift and Alt latch for the next key. */
    private fun press(spec: String, action: Int) {
        val m = machine ?: return
        when (spec) {
            "⇧" -> { if (action == BbNative.UP) { shift = !shift; updateLatches() }; return }
            "ALT" -> { if (action == BbNative.UP) { alt = !alt; updateLatches() }; return }
        }
        val ch = when (spec) {
            "⌫" -> BbNative.KEY_BACKSPACE
            "↵" -> BbNative.KEY_ENTER
            "SPACE" -> ' '.code
            else -> {
                val base = spec[0]
                when {
                    alt && spec.length == 2 -> spec[1].code
                    shift -> base.uppercaseChar().code
                    else -> base.code
                }
            }
        }
        m.key(ch, action)
        if (action == BbNative.UP && (shift || alt)) { shift = false; alt = false; updateLatches() }
    }

    private fun updateLatches() {
        caps["⇧"]?.latched = shift
        caps["ALT"]?.latched = alt
        caps.values.filter { it.label == "⇧" }.forEach { it.latched = shift }
    }

    // ---- hardware keys and gamepads --------------------------------------

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val m = machine
        if (!running || m == null) return super.dispatchKeyEvent(event)
        val code = event.keyCode
        if (code == KeyEvent.KEYCODE_BACK) return super.dispatchKeyEvent(event)
        val down = event.action == KeyEvent.ACTION_DOWN
        val up = event.action == KeyEvent.ACTION_UP
        if (!down && !up) return super.dispatchKeyEvent(event)
        val action = if (down) (if (event.repeatCount > 0) BbNative.REPEAT else BbNative.DOWN) else BbNative.UP
        when (code) {
            KeyEvent.KEYCODE_DPAD_LEFT -> { if (down) m.trackball(-1, 0); return true }
            KeyEvent.KEYCODE_DPAD_RIGHT -> { if (down) m.trackball(1, 0); return true }
            KeyEvent.KEYCODE_DPAD_UP -> { if (down) m.trackball(0, -1); return true }
            KeyEvent.KEYCODE_DPAD_DOWN -> { if (down) m.trackball(0, 1); return true }
            KeyEvent.KEYCODE_DPAD_CENTER, KeyEvent.KEYCODE_BUTTON_A -> { if (event.repeatCount == 0) m.click(down); return true }
            KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_ESCAPE -> { m.key(BbNative.KEY_ESCAPE, action); return true }
            KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_MENU -> { m.key(BbNative.KEY_MENU, action); return true }
            KeyEvent.KEYCODE_BUTTON_X -> { m.key(' '.code, action); return true }
            KeyEvent.KEYCODE_ENTER -> { m.key(BbNative.KEY_ENTER, action); return true }
            KeyEvent.KEYCODE_DEL -> { m.key(BbNative.KEY_BACKSPACE, action); return true }
        }
        val ch = event.getUnicodeChar(event.metaState)
        if (ch > 0) { m.key(ch, action); return true }
        return super.dispatchKeyEvent(event)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        val want = intent.getStringExtra("game_id") ?: return
        if (!::dev.isInitialized) return
        val m = findModule(want)
        if (m != null && machine != null) { play(m.first, m.second); return }
        // on the other handheld: become it
        val other = if (m == null) devices.firstOrNull { it !== dev && findModule(want, it) != null } else null
        if (other != null) switchTo(other, want)
        else Toast.makeText(this, "No game called \"$want\"", Toast.LENGTH_LONG).show()
    }

    @Deprecated("Deprecated in Java")
    override fun onBackPressed() {
        if (running) showLibrary() else super.onBackPressed()
    }

    // ---- tilt: the Bold 9900's accelerometer is the phone's, so racing games steer by leaning it

    /** Phone's reading (m/s², x right, y up, z out of the screen) and a gamepad's left stick. */
    private var gx = 0f
    private var gy = 6.9f
    private var gz = 6.9f
    private var stick = 0f

    private fun sendTilt() {
        if (machine == null || !dev.laterOs) return
        val k = 1000f / SensorManager.GRAVITY_EARTH
        // RIM's axes: x as the phone's, y and z the other way round. A stick held over
        // stands in for leaning: right on the stick is the right edge down.
        val x = if (Math.abs(stick) > 0.12f) -stick * 600f else gx * k
        BbNative.tilt(x.toInt().coerceIn(-2000, 2000), (-gy * k).toInt().coerceIn(-2000, 2000),
            (-gz * k).toInt().coerceIn(-2000, 2000))
    }

    private val tiltListener = object : SensorEventListener {
        override fun onSensorChanged(e: SensorEvent) {
            gx = e.values[0]; gy = e.values[1]; gz = e.values[2]
            sendTilt()
        }
        override fun onAccuracyChanged(sensor: Sensor?, accuracy: Int) {}
    }

    override fun dispatchGenericMotionEvent(e: MotionEvent): Boolean {
        if (::dev.isInitialized && dev.laterOs && running && e.action == MotionEvent.ACTION_MOVE &&
            e.source and InputDevice.SOURCE_JOYSTICK == InputDevice.SOURCE_JOYSTICK) {
            stick = e.getAxisValue(MotionEvent.AXIS_X)
            sendTilt()
            // not consumed: the D-pad arrives this way too and still becomes key presses
        }
        return super.dispatchGenericMotionEvent(e)
    }

    override fun onPause() {
        super.onPause()
        (getSystemService(SENSOR_SERVICE) as? SensorManager)?.unregisterListener(tiltListener)
        machine?.pause()
    }

    override fun onResume() {
        super.onResume()
        machine?.resume()
        if (::dev.isInitialized && dev.laterOs) (getSystemService(SENSOR_SERVICE) as? SensorManager)?.let { sm ->
            sm.getDefaultSensor(Sensor.TYPE_ACCELEROMETER)?.let { sm.registerListener(tiltListener, it, SensorManager.SENSOR_DELAY_GAME) }
        }
    }

    override fun onDestroy() {
        ui.removeCallbacksAndMessages(null)
        machine?.pause()
        super.onDestroy()
        // one OS per process: start clean next time
        if (isFinishing) Process.killProcess(Process.myPid())
    }

    companion object {
        private const val SOUNDFONT = "TimGM6mb.sf2"
        private const val REQ_OS = 11
        private const val REQ_APPS = 12
        const val POCKET_LAUNCH = "com.hcode91.pocket.LAUNCH_GAME"
        private const val SLOTS = 4
    }
}
