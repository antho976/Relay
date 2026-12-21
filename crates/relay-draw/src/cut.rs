//! A design laid out, and single layers of it cut out as pictures on nothing: for a tool that makes
//! something else of a design (an Unreal widget), and needs a picture only where that something
//! has no words for what is drawn.

use crate::{fonts::Fonts, paint};
use relay_bus::design::Styles;
use relay_bus::ops::design::GetOut;
use relay_client::design::{boxes, layout, layout::Placed, Rect, Scene};
use std::path::PathBuf;

pub struct Laid {
    pub scene: Scene,
    pub placed: Placed,
    page: String,
    fonts: Fonts,
    assets: PathBuf,
}

/// A layer as a picture: the part of the page it covers, in page px, and its PNG.
pub struct Cut {
    pub area: Rect,
    pub png: Vec<u8>,
}

impl Laid {
    /// `page` of a design as `design.get` gave it, with its layers inside.
    pub fn new(got: GetOut, page: &str) -> Laid {
        let scene = Scene::new(got.nodes).with_styles(Styles { colors: got.colors, styles: got.styles });
        let fonts = Fonts::new(&scene);
        let placed = layout::place(&scene, page, &fonts);
        Laid { scene, placed, page: page.to_string(), fonts, assets: got.assets_dir.into() }
    }

    /// One layer at `scale` picture px a page px, alone on nothing: with what is inside it, or, `alone`,
    /// only its own paint. Over the box it is given, or as far as it paints (a shadow).
    pub fn cut(&self, id: &str, alone: bool, over: Option<Rect>, scale: f64) -> Result<Cut, String> {
        let area = over.or_else(|| boxes::area(&self.scene, &self.placed, &self.fonts, &self.page, &[id.to_string()])).ok_or_else(|| format!("{id} paints nothing"))?;
        let scale = boxes::fit_scale(&area, scale, 4096, boxes::MAX_AREA_PX);
        let shot = paint::Shot { scene: &self.scene, placed: &self.placed, fonts: &self.fonts, page: &self.page, area, scale, assets: &self.assets, poses: None, at_ms: None };
        let png = paint::layer(&shot, id, alone, boxes::picture_size(&area, scale))?.png()?;
        Ok(Cut { area, png })
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_layer_is_cut_out_on_nothing_with_or_without_what_it_holds() {
        let got: GetOut = serde_json::from_value(json!({
            "design": {"id": 1, "project_id": 1, "title": "T", "rev": 1, "pages": 1, "nodes": 4, "created_by": "user", "created_at": "2026-12-21T00:00:00Z", "updated_at": "2026-12-21T00:00:00Z", "updated_by": "user"},
            "assets_dir": "/nowhere", "nodes": [
                {"id": "p", "kind": "page", "fill": "#00FF00"},
                {"id": "card", "parent": "p", "kind": "frame", "x": 10, "y": 10, "w": 40, "h": 20, "radius": 10, "fill": "#FF0000"},
                {"id": "dot", "parent": "card", "kind": "rect", "x": 15, "y": 5, "w": 10, "h": 10, "fill": "#0000FF"},
                {"id": "over", "parent": "p", "kind": "rect", "x": 10, "y": 10, "w": 40, "h": 20, "fill": "#FFFFFF"}]
        })).unwrap();
        let laid = Laid::new(got, "p");
        let at = |alone: bool, x: u32, y: u32| {
            let cut = laid.cut("card", alone, None, 1.).unwrap();
            assert_eq!((cut.area.w, cut.area.h), (40., 20.));
            image::load_from_memory(&cut.png).unwrap().to_rgba8().get_pixel(x, y).0
        };
        assert_eq!((at(false, 0, 0), at(false, 20, 10), at(false, 5, 10)), ([0, 0, 0, 0], [0, 0, 255, 255], [255, 0, 0, 255]), "no page behind it, nothing over it");
        assert_eq!(at(true, 20, 10), [255, 0, 0, 255]);
    }
}
