use remarkable_open_sdk::{PageKey, Uuid, navigation::inserted_successor};
use serde::Deserialize;
use serde_json::json;
use std::{collections::HashSet, env, error::Error, fs::File, io::BufReader, path::Path};

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct Record {
    document_id: String,
    active_page_order: Vec<String>,
    saved_page_id: Option<String>,
}

struct Snapshot {
    document: Uuid,
    order: Vec<Uuid>,
    selected: Option<Uuid>,
}

fn uuid(text: &str) -> Result<Uuid, &'static str> {
    Uuid::parse(text).ok_or("expected a canonical, nonnil page or document UUID")
}

fn read(path: &Path) -> Result<Snapshot, Box<dyn Error>> {
    let record: Record = serde_json::from_reader(BufReader::new(File::open(path)?))?;
    let document = uuid(&record.document_id)?;
    let order = record
        .active_page_order
        .iter()
        .map(|id| uuid(id))
        .collect::<Result<Vec<_>, _>>()?;
    if order.iter().collect::<HashSet<_>>().len() != order.len() {
        return Err("duplicate page in activePageOrder".into());
    }
    let selected = record.saved_page_id.as_deref().map(uuid).transpose()?;
    if selected.is_some_and(|id| !order.contains(&id)) {
        return Err("savedPageId is absent from activePageOrder".into());
    }
    Ok(Snapshot {
        document,
        order,
        selected,
    })
}

fn main() -> Result<(), Box<dyn Error>> {
    let paths: Vec<_> = env::args_os().skip(1).collect();
    let [before_path, after_path] = paths.as_slice() else {
        return Err("usage: observed-page-insertion BEFORE.json AFTER.json".into());
    };
    let before = read(Path::new(before_path))?;
    let after = read(Path::new(after_path))?;
    if before.document != after.document {
        return Err("observations refer to different documents".into());
    }
    let source = PageKey {
        document: before.document,
        page: before
            .selected
            .ok_or("the first observation must identify the original page in savedPageId")?,
    };
    let added =
        inserted_successor(source, &before.order, after.document, &after.order).map(|p| p.page);
    let change = if added.is_some() {
        "single-adjacent-insertion"
    } else if before.order == after.order {
        "same-order"
    } else {
        "different-change"
    };
    let selection = match after.selected {
        None => "unknown",
        Some(id) if Some(id) == added => "inserted",
        Some(id) if id == source.page => "source",
        Some(_) => "other",
    };
    println!(
        "{}",
        json!({
            "change": change, "insertedPageId": added.map(|id| id.to_string()), "savedSelection": selection,
        })
    );
    Ok(())
}
