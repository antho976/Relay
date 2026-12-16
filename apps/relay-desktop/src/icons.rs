//! Relay's outline icons, served to GPUI as SVG: the set the design canvas draws
//! (`relay_client::design::icons`) and the few the design saved beside it.
use gpui::{AssetSource, SharedString, Svg, prelude::*, px, rgb, svg};
use std::borrow::Cow;

fn outline(name: &str) -> Option<&'static str> {
    Some(match name {
        "panel-left" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M9 3 v18",
        "columns-2" => "M5 3 h14 a2 2 0 0 1 2 2 v14 a2 2 0 0 1 -2 2 H5 a2 2 0 0 1 -2 -2 V5 a2 2 0 0 1 2 -2 z M12 3 v18",
        "note" => "M5 4 h14 v10 l-5 5 H5 z M14 19 v-5 h5 M8.5 8.5 h7 M8.5 12 h3.5",
        "stop" => "M7 7h10v10H7z",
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
