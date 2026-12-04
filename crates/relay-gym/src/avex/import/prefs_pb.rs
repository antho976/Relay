//! A reader for the Kotlin app's DataStore file, `settings.preferences_pb`: androidx's
//! `PreferencesProto`, protobuf 3.
//!
//! The layout was confirmed (review decision 1) against the generated classes in
//! `androidx.datastore:datastore-preferences-proto:1.2.1` from the Gradle cache
//! (`PreferencesProto$Value`, `$PreferenceMap`, `$StringSet`; `javap -constants`):
//!
//! ```text
//! message PreferenceMap { map<string, Value> preferences = 1; }   // entry: key = 1, value = 2
//! message Value { oneof value { bool boolean = 1; float float = 2; int32 integer = 3; int64 long = 4;
//!                               string string = 5; StringSet string_set = 6; double double = 7; bytes bytes = 8; } }
//! message StringSet { repeated string strings = 1; }
//! ```
//!
//! Unknown fields are skipped by their wire type, so a newer DataStore still reads.

use std::collections::BTreeMap;

#[derive(Debug, Clone, PartialEq)]
pub enum PrefValue {
    Bool(bool),
    Float(f32),
    Int(i32),
    Long(i64),
    Str(String),
    StringSet(Vec<String>),
    Double(f64),
    Bytes(Vec<u8>),
}

impl PrefValue {
    /// The value as the `settings` table holds it: `true`/`false`, a number in its shortest form,
    /// the text, a string set as a sorted JSON array, bytes as lowercase hex.
    pub fn as_setting(&self) -> String {
        match self {
            PrefValue::Bool(b) => b.to_string(),
            PrefValue::Float(f) => f.to_string(),
            PrefValue::Int(i) => i.to_string(),
            PrefValue::Long(l) => l.to_string(),
            PrefValue::Str(s) => s.clone(),
            PrefValue::StringSet(v) => {
                let mut v = v.clone();
                v.sort();
                v.dedup();
                serde_json::to_string(&v).expect("strings serialize")
            }
            PrefValue::Double(d) => d.to_string(),
            PrefValue::Bytes(b) => b.iter().map(|x| format!("{x:02x}")).collect(),
        }
    }
}

struct Reader<'a> {
    buf: &'a [u8],
    at: usize,
}

impl<'a> Reader<'a> {
    fn done(&self) -> bool { self.at >= self.buf.len() }

    fn varint(&mut self) -> Result<u64, String> {
        let mut v: u64 = 0;
        for shift in (0..64).step_by(7) {
            let b = *self.buf.get(self.at).ok_or("the settings file ends inside a number")?;
            self.at += 1;
            v |= u64::from(b & 0x7f) << shift;
            if b & 0x80 == 0 { return Ok(v); }
        }
        Err("the settings file holds a number too long to be one".into())
    }

    fn take(&mut self, n: usize) -> Result<&'a [u8], String> {
        let end = self.at.checked_add(n).filter(|e| *e <= self.buf.len()).ok_or("the settings file ends inside a field")?;
        let out = &self.buf[self.at..end];
        self.at = end;
        Ok(out)
    }

    fn len_delimited(&mut self) -> Result<&'a [u8], String> {
        let n = self.varint()?;
        self.take(usize::try_from(n).map_err(|_| "a field longer than memory")?)
    }

    /// (field number, wire type)
    fn tag(&mut self) -> Result<(u64, u8), String> {
        let t = self.varint()?;
        Ok((t >> 3, (t & 7) as u8))
    }

    fn skip(&mut self, wire: u8) -> Result<(), String> {
        match wire {
            0 => { self.varint()?; }
            1 => { self.take(8)?; }
            2 => { self.len_delimited()?; }
            5 => { self.take(4)?; }
            w => return Err(format!("the settings file uses wire type {w}, which DataStore never writes")),
        }
        Ok(())
    }
}

fn text(b: &[u8]) -> Result<String, String> {
    String::from_utf8(b.to_vec()).map_err(|_| "the settings file holds text that is not UTF-8".into())
}

fn value(b: &[u8]) -> Result<Option<PrefValue>, String> {
    let mut r = Reader { buf: b, at: 0 };
    let mut out = None;
    while !r.done() {
        let (field, wire) = r.tag()?;
        out = Some(match (field, wire) {
            (1, 0) => PrefValue::Bool(r.varint()? != 0),
            (2, 5) => PrefValue::Float(f32::from_le_bytes(r.take(4)?.try_into().expect("4 bytes"))),
            (3, 0) => PrefValue::Int(r.varint()? as i32),
            (4, 0) => PrefValue::Long(r.varint()? as i64),
            (5, 2) => PrefValue::Str(text(r.len_delimited()?)?),
            (6, 2) => {
                let mut s = Reader { buf: r.len_delimited()?, at: 0 };
                let mut strings = Vec::new();
                while !s.done() {
                    match s.tag()? {
                        (1, 2) => strings.push(text(s.len_delimited()?)?),
                        (_, w) => s.skip(w)?,
                    }
                }
                PrefValue::StringSet(strings)
            }
            (7, 1) => PrefValue::Double(f64::from_le_bytes(r.take(8)?.try_into().expect("8 bytes"))),
            (8, 2) => PrefValue::Bytes(r.len_delimited()?.to_vec()),
            (_, w) => { r.skip(w)?; continue; }
        });
    }
    Ok(out)
}

/// Every preference in the file, by key. A value of a kind this reader does not know is left out;
/// a file that is not protobuf at all is refused.
pub fn decode(bytes: &[u8]) -> Result<BTreeMap<String, PrefValue>, String> {
    let mut r = Reader { buf: bytes, at: 0 };
    let mut out = BTreeMap::new();
    while !r.done() {
        match r.tag()? {
            (1, 2) => {
                let mut e = Reader { buf: r.len_delimited()?, at: 0 };
                let (mut key, mut val) = (String::new(), None);
                while !e.done() {
                    match e.tag()? {
                        (1, 2) => key = text(e.len_delimited()?)?,
                        (2, 2) => val = value(e.len_delimited()?)?,
                        (_, w) => e.skip(w)?,
                    }
                }
                if let Some(v) = val { out.insert(key, v); }
            }
            (_, w) => r.skip(w)?,
        }
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Bytes written out by hand from the layout above, one entry per value kind.
    #[test]
    fn decodes_every_value_kind_and_skips_unknown_fields() {
        fn entry(key: &str, value: &[u8]) -> Vec<u8> {
            let mut e = vec![0x0a, key.len() as u8];
            e.extend(key.as_bytes());
            e.extend([0x12, value.len() as u8]);
            e.extend(value);
            let mut out = vec![0x0a, e.len() as u8];
            out.extend(e);
            out
        }
        let mut file = Vec::new();
        file.extend(entry("b", &[0x08, 0x01]));
        file.extend(entry("f", &[0x15, 0x00, 0x00, 0x70, 0x41])); // 15.0f
        file.extend(entry("i", &[0x18, 0x04]));
        file.extend(entry("l", &[0x20, 0xe8, 0x07]));
        file.extend(entry("s", &[0x2a, 0x02, b'h', b'i']));
        file.extend(entry("ss", &[0x32, 0x08, 0x0a, 0x01, b'z', 0x0a, 0x01, b'a', 0x18, 0x01]));
        file.extend(entry("d", &[0x39, 0, 0, 0, 0, 0, 0, 0x2e, 0x40])); // 15.0
        file.extend(entry("y", &[0x42, 0x02, 0xab, 0x01]));
        file.extend(entry("future", &[0x48, 0x05])); // field 9: unknown, skipped, no value
        file.extend([0x10, 0x07]); // an unknown top-level field
        let m = decode(&file).unwrap();
        assert_eq!(m["b"], PrefValue::Bool(true));
        assert_eq!(m["f"], PrefValue::Float(15.0));
        assert_eq!(m["i"], PrefValue::Int(4));
        assert_eq!(m["l"], PrefValue::Long(1000));
        assert_eq!(m["s"], PrefValue::Str("hi".into()));
        assert_eq!(m["ss"].as_setting(), r#"["a","z"]"#);
        assert_eq!(m["d"].as_setting(), "15");
        assert_eq!(m["y"].as_setting(), "ab01");
        assert!(!m.contains_key("future"));
        assert!(decode(&[0x0a, 0x05, 0x0a]).is_err(), "a truncated file is refused");
        assert!(decode(&[]).unwrap().is_empty());
    }
}
