use remarkable_open_sdk::{PageKey, Uuid, navigation::inserted_successor};

fn id(n: u32) -> Uuid {
    Uuid::parse(&format!("00000000-0000-0000-0000-{n:012x}")).unwrap()
}

#[test]
fn matches_one_new_successor_in_the_same_document() {
    let [doc, a, b, new] = [id(1), id(2), id(3), id(4)];
    let source = PageKey {
        document: doc,
        page: a,
    };
    let target = Some(PageKey {
        document: doc,
        page: new,
    });
    assert_eq!(inserted_successor(source, &[a], doc, &[a, new]), target);
    assert_eq!(
        inserted_successor(source, &[a, b], doc, &[a, new, b]),
        target
    );

    for after in [
        &[a, b][..],
        &[a, b, new],
        &[a, a, b],
        &[b, new, a],
        &[a, new],
        &[new, a, b],
    ] {
        assert_eq!(inserted_successor(source, &[a, b], doc, after), None);
    }
    assert_eq!(
        inserted_successor(source, &[a, b], id(5), &[a, new, b]),
        None
    );
    assert_eq!(inserted_successor(source, &[a, a], doc, &[a, new, a]), None);
    assert_eq!(inserted_successor(source, &[b], doc, &[b, new]), None);
}
