//! Relay's outline icons, served to GPUI as SVG: the set the design canvas draws
//! (`relay_client::design::icons`) and the few the design saved beside it.
use gpui::{AssetSource, SharedString, Svg, prelude::*, px, rgb, svg};
use std::borrow::Cow;

fn outline(name: &str) -> Option<&'static str> {
    Some(match name {
        "panel-left" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M9 3 v18",
        "columns-2" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M12 3 v18",
        "rows-2" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M3 12 h18",
        // A notebook with a pen across it (Notes), and three sparks (skills).
        "note" => "M13.4 2 H6 a2 2 0 0 0 -2 2 v16 a2 2 0 0 0 2 2 h12 a2 2 0 0 0 2 -2 v-7.4 M2 6 h4 M2 10 h4 M2 14 h4 M2 18 h4 M21.378 5.626 a1 1 0 1 0 -3.004 -3.004 l-5.01 5.012 a2 2 0 0 0 -0.506 0.854 l-0.837 2.87 a0.5 0.5 0 0 0 0.62 0.62 l2.87 -0.837 a2 2 0 0 0 0.854 -0.506 z",
        "sparkles" => "M9.937 15.5 A2 2 0 0 0 8.5 14.063 l-6.135 -1.582 a0.5 0.5 0 0 1 0 -0.962 L8.5 9.936 A2 2 0 0 0 9.937 8.5 l1.582 -6.135 a0.5 0.5 0 0 1 0.963 0 L14.063 8.5 A2 2 0 0 0 15.5 9.937 l6.135 1.581 a0.5 0.5 0 0 1 0 0.964 L15.5 14.063 a2 2 0 0 0 -1.437 1.437 l-1.582 6.135 a0.5 0.5 0 0 1 -0.963 0 z M20 3 v4 M22 5 h-4",
        "stop" => "M7 7h10v10H7z",
        "pin" => "M12 16 v5 M8 3 h8 M9.5 3 v6.5 L6.5 14 v2 h11 v-2 l-3 -4.5 V3",
        "pen-tool" => "M15.707 21.293 a1 1 0 0 1 -1.414 0 l-1.586 -1.586 a1 1 0 0 1 0 -1.414 l5.586 -5.586 a1 1 0 0 1 1.414 0 l1.586 1.586 a1 1 0 0 1 0 1.414 z M18 13 l-1.375 -6.874 a1 1 0 0 0 -0.746 -0.776 L3.235 2.028 a1 1 0 0 0 -1.207 1.207 L5.35 15.879 a1 1 0 0 0 0.776 0.746 L13 18 M2.3 2.3 l7.286 7.286 M11 9 a2 2 0 1 0 0 4 a2 2 0 1 0 0 -4 z",
        // The kinds of file (design 55, sheet 12), saved to Relay's set from the design.
        "file-archive" => "M5 3 h14 v18 H5 z M12 3 v3 M12 8.5 v3 M10 14 h4 v3.5 h-4 z",
        "file-asset" => "M12 3 l8 4.5 v9 L12 21 l-8 -4.5 v-9 z M4 7.5 l8 4.5 l8 -4.5 M12 12 v9",
        "file-audio" => "M9 17.5 V5.5 l10 -2 v11.5 M9 17.5 a2.75 2.75 0 1 1 -5.5 0 a2.75 2.75 0 0 1 5.5 0 z M19 15 a2.75 2.75 0 1 1 -5.5 0 a2.75 2.75 0 0 1 5.5 0 z",
        "file-braces" => "M9 4 C7 4 6 5 6 7 v2.5 C6 11 5 12 3.5 12 C5 12 6 13 6 14.5 V17 c0 2 1 3 3 3 M15 4 c2 0 3 1 3 3 v2.5 c0 1.5 1 2.5 2.5 2.5 c-1.5 0 -2.5 1 -2.5 2.5 V17 c0 2 -1 3 -3 3",
        "file-code" => "M8 7 l-5 5 l5 5 M16 7 l5 5 l-5 5 M14 5 l-4 14",
        "file-config" => "M8 4 H4 v16 h4 M16 4 h4 v16 h-4 M9.5 12 h5",
        "file-cpp" => "M13 7.5 A6 6 0 1 0 13 16.5 M16 12 h5.5 M18.75 9.25 v5.5",
        "file-font" => "M5 19 L12 4 l7 15 M7.8 13 h8.4",
        "file-image" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M9 7 a2 2 0 1 0 0 4 a2 2 0 1 0 0 -4 z M21 15 l-3.1 -3.1 a2 2 0 0 0 -2.8 0 L6 21",
        "file-js" => "M8 5 h8 M14 5 v10.5 a4 4 0 0 1 -8 0",
        "file-kotlin" => "M6 4 v16 M18 4 L6 13.5 M10.5 10 l7.5 10",
        "file-markdown" => "M3 17 V7 l4.5 5.5 L12 7 v10 M18 7 v9 M14.5 13 l3.5 4 l3.5 -4",
        "file-python" => "M7 20 V4 h6 a4.5 4.5 0 0 1 0 9 H7",
        "file-shell" => "M4 6 l6 6 l-6 6 M12 18 h8",
        "file-style" => "M9.5 4 L7.5 20 M16.5 4 l-2 16 M4.5 9 h16 M3.5 15 h16",
        "file-table" => "M3 5 h18 v14 H3 z M3 10 h18 M3 14.5 h18 M9.5 5 v14",
        "file-text" => "M4 7 h16 M4 12 h16 M4 17 h10",
        "file-ts" => "M5 5 h14 M12 5 v15",
        "file-video" => "M3 6 h18 v12 H3 z M10 9.5 v5 l4.5 -2.5 z",
        "file-web" => "M9 6 l-6 6 l6 6 M15 6 l6 6 l-6 6",
        // The design's strip and its list of layers: a corner's radius, how solid a layer is, and
        // what each kind of layer is.
        "corner" => "M4 20 V12 a8 8 0 0 1 8 -8 h8",
        "opacity" => "M12 3 a9 9 0 1 0 0 18 a9 9 0 0 0 0 -18 z M12 3 v18 M12 8 h7.5 M12 12 h9 M12 16 h7.5",
        "shape-frame" => "M7 3 v18 M17 3 v18 M3 7 h18 M3 17 h18",
        "shape-group" => "M3 8 V3 h5 M16 3 h5 v5 M21 16 v5 h-5 M8 21 H3 v-5",
        "shape-rect" => "M4 5 h16 v14 H4 z",
        "shape-ellipse" => "M12 4 a8 8 0 1 0 0 16 a8 8 0 0 0 0 -16 z",
        "shape-line" => "M5 19 L19 5",
        "shape-text" => "M5 7 V4 h14 v3 M12 4 v16 M9 20 h6",
        "shape-polygon" => "M12 4 l9 16 H3 z",
        // Layers lined up: the side they come to with two of them, or the two sides a gap is shared
        // between; the canvas's notes.
        "line-left" => "M4 3 v18 M8 6 h12 v4 H8 z M8 14 h7 v4 H8 z",
        "line-middle" => "M12 3 v3 M12 10 v4 M12 18 v3 M5 6 h14 v4 H5 z M8 14 h8 v4 H8 z",
        "line-right" => "M20 3 v18 M4 6 h12 v4 H4 z M9 14 h7 v4 H9 z",
        "line-top" => "M3 4 h18 M6 8 h4 v12 H6 z M14 8 h4 v7 h-4 z",
        "line-centre" => "M3 12 h3 M10 12 h4 M18 12 h3 M6 5 h4 v14 H6 z M14 8 h4 v8 h-4 z",
        "line-bottom" => "M3 20 h18 M6 4 h4 v12 H6 z M14 9 h4 v7 h-4 z",
        "share-across" => "M4 4 v16 M20 4 v16 M10 8 h4 v8 h-4 z",
        "share-down" => "M4 4 h16 M4 20 h16 M8 10 h8 v4 H8 z",
        "shape-sticky" => "M4 4 h16 v10 l-6 6 H4 z M14 20 v-6 h6",
        // Sound off: the speaker of `volume` with a cross where its waves were.
        "volume-x" => "M11 5 6 9H2v6h4l5 4z M16 9 l6 6 M22 9 l-6 6",
        // A chat's pull request (the side list): open, merged, closed, and its branch deleted.
        "git-pull-request" => "M15 18 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M3 6 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M13 6 h3 a2 2 0 0 1 2 2 v7 M6 9 v12",
        "git-merge" => "M15 18 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M3 6 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M6 21 V9 a9 9 0 0 0 9 9",
        "git-pull-request-closed" => "M3 6 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M6 9 v12 M21 3 l-6 6 M21 9 l-6 -6 M18 11.5 V15 M15 18 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0",
        "git-branch-minus" => "M15 6 a9 9 0 0 0 -9 9 V3 M21 18 h-6 M15 6 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0 M3 18 a3 3 0 1 0 6 0 a3 3 0 1 0 -6 0",
        "folder-open" => "M3 18 V5.5 h6 l2 2.5 h8 v3 M3 18 l2.8 -7 H22 l-2.8 7 z",
        _ => return relay_client::design::icons::path(name),
    })
}

/// Serves `icon/<name>.<size>.svg`: the outline at a stroke that is 1.5 px drawn at `size`.
/// The kit's controls ask for their own icons as `icons/<name>.svg` (the jump to the latest
/// message, a scroll key): they get Relay's outline of that name, drawn for 16 px.
pub struct Assets;

impl AssetSource for Assets {
    fn load(&self, path: &str) -> anyhow::Result<Option<Cow<'static, [u8]>>> {
        let own = path.strip_prefix("icon/").and_then(|rest| rest.strip_suffix(".svg")).and_then(|rest| rest.rsplit_once('.'));
        let kit = path.strip_prefix("icons/").and_then(|rest| rest.strip_suffix(".svg")).map(|name| (name, "16"));
        let Some((name, size)) = own.or(kit) else { return Ok(None) };
        let (Some(d), Ok(size)) = (outline(name), size.parse::<f32>()) else { return Ok(None) };
        let stroke = 1.5 * 24. / size.max(8.);
        Ok(Some(Cow::Owned(format!(
            r#"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="{stroke:.2}" stroke-linecap="round" stroke-linejoin="round"><path d="{d}"/></svg>"#
        ).into_bytes())))
    }

    fn list(&self, _: &str) -> anyhow::Result<Vec<SharedString>> {
        Ok(Vec::new())
    }
}

/// The icon `name`, `size` px square, in `color`.
pub fn icon(name: &str, size: u32, color: u32) -> Svg {
    svg().path(SharedString::from(format!("icon/{name}.{size}.svg"))).size(px(size as f32)).flex_none().text_color(rgb(color))
}
