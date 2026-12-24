package com.quietsoftware.relay.core.design

/**
 * What a page shows on the PC that the phone leaves out or shows otherwise, counted over the
 * page's visible nodes, for the one-line caption under it (feature-phone §7):
 *
 * - [blur]: nodes with a layer `blur`, drawn sharp, or a `backdrop_blur`, whose ground is drawn
 *   unfrosted.
 * - [glow]: texts, lines, paths and icons casting a shadow (a glow), drawn without it.
 * - [svg]: SVG pictures, shown as a placeholder (Android has no SVG decoder).
 * - [unknown]: nodes of a kind this phone does not know, what a frame with a layout it does not
 *   know holds, and nodes it could not read at all ([DesignGot.unreadable]).
 * - [deep]: nodes more than [DesignScene.MAX_DEPTH] below their page.
 * - [models]: frames with a 3D `model`, drawn as the frame alone (the PC draws the object).
 * - [plain]: nodes drawn in a plainer form: a line without its words or with other arrowheads or
 *   sides, words without their outline or gradient, a picture without its tones or position, a
 *   polygon with sharp corners, a stroke inside its edge.
 * - [moving]: nodes with `motion`: the PC plays them, the phone shows them at rest.
 */
data class Omissions(
    val blur: Int = 0,
    val glow: Int = 0,
    val svg: Int = 0,
    val unknown: Int = 0,
    val deep: Int = 0,
    val moving: Int = 0,
    val models: Int = 0,
    val plain: Int = 0,
) {
    /** Whether the phone draws the page as the PC does, at rest. */
    val none: Boolean get() = this == Omissions()
}

/**
 * [Omissions] of [page]'s subtree in [scene]: a hidden node and what it holds count for nothing,
 * as neither side draws them. [unreadable] is the reply's count of nodes the phone could not
 * read, which are counted unknown. A walk with a list, not recursion.
 */
fun omissions(scene: DesignScene, page: String, unreadable: Int = 0): Omissions {
    var blur = 0
    var glow = 0
    var svg = 0
    var unknown = unreadable
    var deep = 0
    var moving = 0
    var models = 0
    var plain = 0
    // Each id with whether it is left out with what holds it (too deep, or under an unknown layout).
    val todo = ArrayDeque<Pair<String, Int>>()
    scene.children(page).forEach { todo.addLast(it to KEEP) }
    while (todo.isNotEmpty()) {
        val (id, why) = todo.removeLast()
        val n = scene.node(id) ?: continue
        if (n.isHidden) continue
        when {
            why == UNDER_UNKNOWN -> unknown++
            why == TOO_DEEP || scene.tooDeep(id) -> deep++
            n.kind !in DesignValues.kinds -> unknown++
            else -> {
                if ((n.blur ?: 0.0) > 0.0 || (n.backdropBlur ?: 0.0) > 0.0) blur++
                if (castsOuterOnly(n.kind) && effectiveShadows(n).isNotEmpty()) glow++
                if (n.kind == "image" && n.src.orEmpty().endsWith(".svg", ignoreCase = true)) svg++
                if (n.motion != null) moving++
                if (n.model != null) models++
                if (plainer(n)) plain++
            }
        }
        val inner = when {
            why != KEEP -> why
            scene.tooDeep(id) -> TOO_DEEP
            n.kind !in DesignValues.kinds -> continue
            n.kind == "frame" && n.layout != null && n.layout !in DesignValues.layouts -> UNDER_UNKNOWN
            else -> KEEP
        }
        scene.children(id).forEach { todo.addLast(it to inner) }
    }
    return Omissions(blur, glow, svg, unknown, deep, moving, models, plain)
}

/** Whether the phone draws [n] in a plainer form than the PC. */
private fun plainer(n: DesignNode): Boolean {
    val round = listOf(n.arrowStart to n.arrowStartKind, n.arrowEnd to n.arrowEndKind).any { (head, kind) -> head == true && kind != null && kind != "triangle" }
    return when (n.kind) {
        "line" -> !n.text.isNullOrEmpty() || round || n.fromSide != null || n.toSide != null
        "text" -> n.stroke != null || n.gradient != null
        "image" -> n.adjust != null || (n.position != null && n.fit != "stretch")
        "polygon" -> (n.radius ?: 0.0) > 0.0
        else -> false
    } || (n.strokeAlign != null && n.strokeAlign != "inside" && (n.stroke != null || n.strokeGradient != null))
}

private const val KEEP = 0
private const val TOO_DEEP = 1
private const val UNDER_UNKNOWN = 2
