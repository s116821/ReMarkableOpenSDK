#![cfg(feature = "native-adapter")]

use remarkable_open_sdk::native_adapter::*;
use remarkable_open_sdk::{OperationId, PageKey, Uuid};

fn id(n: u32) -> Uuid {
    Uuid::parse(&format!("00000000-0000-0000-0000-{n:012x}")).unwrap()
}
fn facts() -> ReaderFacts {
    ReaderFacts::new(
        PageKey {
            document: id(10),
            page: id(2),
        },
        vec![id(1), id(2), id(3)],
    )
    .unwrap()
}
fn insertion() -> InsertAfter {
    InsertAfter {
        source: facts(),
        target: id(4),
    }
}
fn scope() -> ConnectionIdentity {
    ConnectionIdentity {
        runtime: RuntimeIdentity {
            profile_sha256: [1; 32],
            executable_sha256: [2; 32],
            adapter_sha256: [3; 32],
            boot: id(20),
            pid: 17,
            start_ticks: 450,
            activation: id(21),
        },
        connection: id(22),
        server_nonce: None,
    }
}
fn session() -> Session {
    let mut value = Session::new(scope(), OperationId(id(23))).unwrap();
    let mut ready = value.hello().unwrap();
    ready.message = Message::Ready;
    ready.scope.server_nonce = Some(id(24));
    value.accept_ready(&ready).unwrap();
    value
}
fn response(request: &Frame, reply: Reply) -> Frame {
    Frame {
        message: Message::Response {
            request_sha256: request.fingerprint().unwrap(),
            reply,
        },
        ..request.clone()
    }
}
fn inserted() -> Reply {
    Reply::InsertionObserved {
        target: PageKey {
            document: id(10),
            page: id(4),
        },
        after_order: vec![id(1), id(2), id(4), id(3)],
    }
}

fn text_insertion() -> TextInsertion {
    TextInsertion {
        page: facts().page(),
        before: "Q: What?".into(),
        after: "\nEarlier exchange".into(),
        text: "\nA: Café.".into(),
    }
}

#[test]
fn text_edits_require_v4_and_correlate_mutation_replies() {
    for (command, confirmation, code, wrong) in [
        (
            Command::InsertText(text_insertion()),
            Reply::TextInserted,
            15,
            Reply::TextRemoved,
        ),
        (
            Command::RemoveText(text_insertion()),
            Reply::TextRemoved,
            16,
            Reply::TextInserted,
        ),
    ] {
        assert!(command.is_effectful());
        let debug = format!("{command:?}");
        for private in ["What?", "Earlier exchange", "Café"] {
            assert!(!debug.contains(private));
        }

        let mut client = session();
        let operation = OperationId(id(95));
        let request = client.begin(operation, command.clone()).unwrap();
        let bytes = request.encode().unwrap();
        assert_eq!(Frame::decode(&bytes[4..]).unwrap(), request);
        let history = HistoricalFrame::decode(&bytes).unwrap();
        assert!(!format!("{history:?}").contains("bytes:"));

        let reply = response(&request, confirmation.clone());
        let encoded_reply = reply.encode().unwrap();
        assert_eq!(encoded_reply.last(), Some(&code));
        assert_eq!(Frame::decode(&encoded_reply[4..]).unwrap(), reply);
        for mut frame in [bytes, encoded_reply] {
            for revision in [1u16, 2, 3] {
                frame[8..10].copy_from_slice(&revision.to_be_bytes());
                assert!(HistoricalFrame::decode(&frame).is_err());
            }
        }
        assert_eq!(
            client.complete(&response(&request, wrong)),
            Err(ProtocolError::WrongResponse)
        );
        assert_eq!(client.complete(&reply), Ok(confirmation));

        let request = client.begin(OperationId(id(97)), command.clone()).unwrap();
        let rejected = Reply::Rejected(Rejection::ExecutorBeforeMutation);
        assert_eq!(
            client.complete(&response(&request, rejected.clone())),
            Ok(rejected)
        );

        let operation = OperationId(id(98));
        let request = client.begin(operation, command).unwrap();
        assert_eq!(
            client.complete(&response(&request, Reply::Indeterminate)),
            Ok(Reply::Indeterminate)
        );
        assert_eq!(
            client.close(),
            LostRequest::Indeterminate {
                operation,
                request_sha256: request.fingerprint().unwrap(),
            }
        );
    }
}

#[test]
fn show_pending_is_page_scoped_and_correlates_the_v4_reply() {
    let page = facts().page();
    let command = Command::ShowPending(page);
    assert!(!command.is_effectful());

    let mut client = session();
    let request = client.begin(OperationId(id(95)), command.clone()).unwrap();
    let bytes = request.encode().unwrap();
    let request_tail = &bytes[bytes.len() - 33..];
    assert_eq!(request_tail[0], 16);
    assert_eq!(&request_tail[1..17], page.document.as_bytes());
    assert_eq!(&request_tail[17..], page.page.as_bytes());
    let reply = response(&request, Reply::PendingShown);
    let reply_bytes = reply.encode().unwrap();
    assert_eq!(reply_bytes.last(), Some(&19));
    assert_eq!(reply_bytes.len(), bytes.len());
    for (encoded, frame) in [(&bytes, &request), (&reply_bytes, &reply)] {
        assert_eq!(&Frame::decode(&encoded[4..]).unwrap(), frame);
        for revision in [1u16, 2, 3] {
            let mut legacy = encoded.to_vec();
            legacy[8..10].copy_from_slice(&revision.to_be_bytes());
            assert!(HistoricalFrame::decode(&legacy).is_err());
        }
        let mut extra = encoded[4..].to_vec();
        extra.push(0);
        assert!(Frame::decode(&extra).is_err());
    }
    for offset in [32, 16] {
        let mut nil = bytes[4..].to_vec();
        let start = nil.len() - offset;
        nil[start..start + 16].fill(0);
        assert_eq!(Frame::decode(&nil), Err(ProtocolError::InvalidIdentity));
    }

    assert_eq!(
        client.complete(&response(&request, Reply::Observed(facts()))),
        Err(ProtocolError::WrongResponse)
    );
    let wrong_digest = Frame {
        message: Message::Response {
            request_sha256: [0; 32],
            reply: Reply::PendingShown,
        },
        ..request.clone()
    };
    assert_eq!(
        client.complete(&wrong_digest),
        Err(ProtocolError::WrongResponse)
    );
    assert_eq!(client.complete(&reply), Ok(Reply::PendingShown));
    let next = client.begin(OperationId(id(96)), Command::Observe).unwrap();
    assert_eq!(
        client.complete(&response(&next, Reply::PendingShown)),
        Err(ProtocolError::WrongResponse)
    );
    assert_eq!(
        client.complete(&response(&next, Reply::Observed(facts()))),
        Ok(Reply::Observed(facts()))
    );
    client.begin(OperationId(id(97)), command).unwrap();
    assert_eq!(client.close(), LostRequest::NoPendingMutation);
}

#[test]
fn previous_ink_correlates_whole_crossing_bounds_without_mutation() {
    let selected = facts().page();
    let previous = id(1);
    let region = InkRect {
        x: 400,
        y: 500,
        width: 24,
        height: 30,
    };
    let command = Command::InspectPreviousInk {
        selected,
        previous,
        region,
    };
    assert!(!command.is_effectful());
    assert!(!format!("{command:?}").contains("400"));
    let mut client = session();
    let request = client.begin(OperationId(id(95)), command.clone()).unwrap();
    let bytes = request.encode().unwrap();
    assert_eq!(Frame::decode(&bytes[4..]).unwrap(), request);
    let mut expected_request = vec![15];
    expected_request.extend(selected.document.as_bytes());
    expected_request.extend(selected.page.as_bytes());
    expected_request.extend(previous.as_bytes());
    expected_request.extend([1, 144, 1, 244, 0, 24, 0, 30]);
    assert!(bytes.ends_with(&expected_request));

    let crossing = InkRect { x: 390, ..region };
    let whole = Reply::PreviousInk(vec![crossing]);
    assert!(!format!("{whole:?}").contains("390"));
    let reply = response(&request, whole.clone());
    let encoded_reply = reply.encode().unwrap();
    assert!(encoded_reply.ends_with(&[18, 0, 1, 1, 134, 1, 244, 0, 24, 0, 30]));
    assert_eq!(Frame::decode(&encoded_reply[4..]).unwrap(), reply);
    for mut frame in [bytes, encoded_reply] {
        for revision in [1u16, 2, 3] {
            frame[8..10].copy_from_slice(&revision.to_be_bytes());
            assert!(HistoricalFrame::decode(&frame).is_err());
        }
    }
    let outside = InkRect { x: 424, ..region };
    for wrong in [Reply::Observed(facts()), Reply::PreviousInk(vec![outside])] {
        assert_eq!(
            client.complete(&response(&request, wrong)),
            Err(ProtocolError::WrongResponse)
        );
    }
    assert_eq!(client.complete(&reply), Ok(whole));
    let empty = client.begin(OperationId(id(96)), command).unwrap();
    assert_eq!(
        client.complete(&response(&empty, Reply::PreviousInk(vec![]))),
        Ok(Reply::PreviousInk(vec![]))
    );
    let observation = client.begin(OperationId(id(97)), Command::Observe).unwrap();
    assert_eq!(
        client.complete(&response(&observation, Reply::PreviousInk(vec![crossing]))),
        Err(ProtocolError::WrongResponse)
    );
}

#[test]
fn previous_ink_refuses_invalid_rectangles_pages_and_counts() {
    let selected = facts().page();
    let region = InkRect {
        x: 1403,
        y: 1871,
        width: 1,
        height: 1,
    };
    let mut client = session();
    let request = client
        .begin(
            OperationId(id(95)),
            Command::InspectPreviousInk {
                selected,
                previous: id(1),
                region,
            },
        )
        .unwrap();
    let bytes = request.encode().unwrap();
    let rect_offset = bytes.len() - 8;
    let previous_offset = rect_offset - 16;
    let mut missing = bytes.clone();
    missing[previous_offset..rect_offset].fill(0);
    assert_eq!(
        Frame::decode(&missing[4..]),
        Err(ProtocolError::InvalidIdentity)
    );
    let mut identical = bytes.clone();
    identical[previous_offset..rect_offset].copy_from_slice(selected.page.as_bytes());
    assert_eq!(
        Frame::decode(&identical[4..]),
        Err(ProtocolError::InvalidIdentity)
    );
    let invalid_request = Frame {
        message: Message::Request(Command::InspectPreviousInk {
            selected,
            previous: selected.page,
            region,
        }),
        ..request.clone()
    };
    assert_eq!(
        invalid_request.encode(),
        Err(ProtocolError::InvalidIdentity)
    );

    let valid_reply = response(&request, Reply::PreviousInk(vec![region]));
    let reply_bytes = valid_reply.encode().unwrap();
    for width in [0u16, 2, u16::MAX] {
        let invalid_rect = InkRect { width, ..region };
        let invalid_request = Frame {
            message: Message::Request(Command::InspectPreviousInk {
                selected,
                previous: id(1),
                region: invalid_rect,
            }),
            ..request.clone()
        };
        let invalid_reply = response(&request, Reply::PreviousInk(vec![invalid_rect]));
        for frame in [invalid_request, invalid_reply] {
            assert_eq!(frame.encode(), Err(ProtocolError::Malformed));
        }
        for mut frame in [bytes.clone(), reply_bytes.clone()] {
            let width_offset = frame.len() - 4;
            frame[width_offset..width_offset + 2].copy_from_slice(&width.to_be_bytes());
            assert_eq!(Frame::decode(&frame[4..]), Err(ProtocolError::Malformed));
        }
    }

    let max_reply = response(&request, Reply::PreviousInk(vec![region; 512]));
    let max_bytes = max_reply.encode().unwrap();
    assert_eq!(Frame::decode(&max_bytes[4..]).unwrap(), max_reply);
    assert_eq!(
        response(&request, Reply::PreviousInk(vec![region; 513])).encode(),
        Err(ProtocolError::TooLarge)
    );
    let mut too_many = reply_bytes;
    let count_offset = too_many.len() - 10;
    too_many[count_offset..count_offset + 2].copy_from_slice(&513u16.to_be_bytes());
    assert_eq!(Frame::decode(&too_many[4..]), Err(ProtocolError::TooLarge));
}

#[test]
fn only_the_issuing_session_can_acknowledge_its_pending_draft_once() {
    let binding = DraftBinding {
        page: facts().page(),
        key_combination: 0,
        commit: "\n".into(),
        before: "Title\n\n".into(),
        after: "A: 4".into(),
    };
    for wait in [
        Command::WaitForDraft(binding.clone()),
        Command::WaitForDraftWithProgress(binding.clone()),
        Command::WaitForDraftWithHint(binding),
    ] {
        check_wait_acknowledgement(wait);
    }
}

fn check_wait_acknowledgement(wait: Command) {
    let mut client = session();
    assert!(!wait.is_effectful());
    let request = client.begin(OperationId(id(90)), wait.clone()).unwrap();
    let refusal = Reply::Rejected(Rejection::UnknownIdentity);
    assert_eq!(
        client.complete(&response(&request, refusal.clone())),
        Ok(refusal)
    );
    let request = client.begin(OperationId(id(91)), wait.clone()).unwrap();
    let draft = OperationId(id(92));
    let submitted = Reply::DraftSubmitted {
        draft,
        revision: 5,
        text: "double that".into(),
    };
    assert!(!format!("{submitted:?}").contains("double that"));
    for wrong in [
        Reply::PendingShown,
        Reply::Indeterminate,
        Reply::ReplacementSubmitted {
            submission: draft,
            revision: 5,
            text: "double that".into(),
        },
    ] {
        assert_eq!(
            client.complete(&response(&request, wrong)),
            Err(ProtocolError::WrongResponse)
        );
    }
    client.complete(&response(&request, submitted)).unwrap();
    for edit in [
        Command::InsertText(text_insertion()),
        Command::RemoveText(text_insertion()),
        wait,
    ] {
        assert_eq!(
            client.prepare(OperationId(id(95)), edit),
            Err(ProtocolError::Busy)
        );
    }
    let ack = Command::AcknowledgeDraft {
        draft,
        retained: true,
    };
    assert!(ack.is_effectful());
    assert!(
        !Command::AcknowledgeDraft {
            draft,
            retained: false
        }
        .is_effectful()
    );
    assert!(session().prepare(OperationId(id(93)), ack.clone()).is_err());
    let wrong = Command::AcknowledgeDraft {
        draft: OperationId(id(87)),
        retained: true,
    };
    assert!(client.prepare(OperationId(id(93)), wrong).is_err());
    let request = client.begin(OperationId(id(93)), ack.clone()).unwrap();
    client
        .complete(&response(&request, Reply::DraftPreserved))
        .unwrap();
    assert!(client.prepare(OperationId(id(94)), ack).is_err());
}

#[test]
fn a_submitted_replacement_does_not_authorize_a_clear() {
    let binding = DraftBinding {
        page: facts().page(),
        key_combination: 0x05000004,
        commit: String::new(),
        before: "Title\n\n".into(),
        after: "Q: café\nA: 4".into(),
    };
    let wait = |span| Command::WaitForDraftOrReplacement {
        binding: binding.clone(),
        span,
    };
    let mut client = session();
    let id1 = OperationId(id(91));
    for span in [0..8, 2..3, 3..3, 3..7, 7..8, 3..100] {
        assert_eq!(
            client.prepare(id1, wait(span)),
            Err(ProtocolError::Malformed)
        );
    }

    let submission = OperationId(id(92));
    let edit = |text: &str| Reply::ReplacementSubmitted {
        submission,
        revision: 5,
        text: text.into(),
    };
    let replacement = edit("caffè");
    assert!(!format!("{replacement:?}").contains("caffè"));
    let mut legacy = session();
    let ordinary = legacy
        .begin(id1, Command::WaitForDraft(binding.clone()))
        .unwrap();
    assert_eq!(
        legacy.complete(&response(&ordinary, replacement.clone())),
        Err(ProtocolError::WrongResponse)
    );
    let request = client.begin(id1, wait(3..8)).unwrap();
    for wrong in [
        response(&ordinary, replacement.clone()),
        response(&request, edit("café")),
    ] {
        assert_eq!(client.complete(&wrong), Err(ProtocolError::WrongResponse));
    }
    let reply = response(&request, replacement.clone());
    assert_eq!(client.complete(&reply), Ok(replacement));
    assert_eq!(client.complete(&reply), Err(ProtocolError::WrongResponse));
    let clear = Command::AcknowledgeDraft {
        draft: submission,
        retained: true,
    };
    assert_eq!(
        client.prepare(OperationId(id(93)), clear),
        Err(ProtocolError::WrongResponse)
    );

    // The same listener still offers a clear for an ordinary top insertion.
    let next = client.begin(OperationId(id(94)), wait(3..8)).unwrap();
    let draft = OperationId(id(95));
    client
        .complete(&response(
            &next,
            Reply::DraftSubmitted {
                draft,
                revision: 6,
                text: "double that".into(),
            },
        ))
        .unwrap();
    assert_eq!(
        client.prepare(OperationId(id(96)), wait(3..8)),
        Err(ProtocolError::Busy)
    );
    client
        .begin(
            OperationId(id(96)),
            Command::AcknowledgeDraft {
                draft,
                retained: true,
            },
        )
        .unwrap();
}

#[test]
fn every_fragment_boundary_and_coalesced_frames() {
    let frame = session()
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    let bytes = frame.encode().unwrap();
    for split in 0..bytes.len() {
        let mut decoder = Decoder::default();
        assert_eq!(decoder.feed(&bytes[..split]).unwrap(), (split, None));
        assert_eq!(
            decoder.feed(&bytes[split..]).unwrap(),
            (bytes.len() - split, Some(frame.clone()))
        );
    }
    let mut decoder = Decoder::default();
    for (n, byte) in bytes.iter().enumerate() {
        let (used, result) = decoder.feed(&[*byte]).unwrap();
        assert_eq!(used, 1);
        assert_eq!(result, (n + 1 == bytes.len()).then(|| frame.clone()));
    }
    let joined = [bytes.clone(), bytes.clone()].concat();
    let (used, first) = decoder.feed(&joined).unwrap();
    assert_eq!((used, first), (bytes.len(), Some(frame.clone())));
    assert_eq!(
        decoder.feed(&joined[used..]).unwrap(),
        (bytes.len(), Some(frame))
    );
}

#[test]
fn every_truncation_fails_decode_and_eof_never_completes() {
    let frame = session()
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    let bytes = frame.encode().unwrap();
    for end in 0..bytes.len() {
        let mut decoder = Decoder::default();
        assert_eq!(decoder.feed(&bytes[..end]).unwrap().1, None);
        decoder.close();
        assert_eq!(decoder.feed(&bytes[end..]), Err(ProtocolError::Closed));
        if end >= 4 {
            assert!(Frame::decode(&bytes[4..end]).is_err());
        }
    }
}

#[test]
fn rejects_lengths_before_allocating_or_consuming_payload() {
    for length in [0, (MAX_CAPTURE_FRAME + 1) as u32, u32::MAX] {
        let mut bytes = length.to_be_bytes().to_vec();
        bytes.extend(vec![0; 200_000]);
        let mut decoder = Decoder::default();
        assert!(decoder.feed(&bytes).is_err());
        assert_eq!(decoder.feed(&[]), Err(ProtocolError::Closed));
    }
}

#[test]
fn rejects_unknown_schema_trailing_bytes_nil_ids_and_duplicate_order() {
    let frame = session()
        .begin(OperationId(id(30)), Command::Observe)
        .unwrap();
    let bytes = frame.encode().unwrap();
    for revision in [1, 2, 3, 5] {
        let mut incompatible = bytes[4..].to_vec();
        incompatible[5] = revision;
        assert_eq!(
            Frame::decode(&incompatible),
            Err(ProtocolError::UnsupportedVersion)
        );
    }
    let mut unknown = bytes[4..].to_vec();
    *unknown.last_mut().unwrap() = 255;
    assert_eq!(Frame::decode(&unknown), Err(ProtocolError::Malformed));
    let mut trailing = bytes[4..].to_vec();
    trailing.push(0);
    assert_eq!(Frame::decode(&trailing), Err(ProtocolError::Malformed));
    let mut nil_boot = bytes[4..].to_vec();
    nil_boot[102..118].fill(0);
    assert_eq!(
        Frame::decode(&nil_boot),
        Err(ProtocolError::InvalidIdentity)
    );
    assert!(ReaderFacts::new(facts().page(), vec![id(2), id(2)]).is_err());
    assert!(ReaderFacts::new(facts().page(), vec![id(1), id(3)]).is_err());
    let mut bad = scope();
    bad.runtime.start_ticks = 0;
    assert!(Session::new(bad, OperationId(id(23))).is_err());
}

#[test]
fn handshake_rejects_each_changed_runtime_component_and_connection() {
    let original = scope();
    let mut changes = vec![];
    let mut changed = original.clone();
    changed.runtime.profile_sha256[0] ^= 1;
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.executable_sha256[0] ^= 1;
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.adapter_sha256[0] ^= 1;
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.boot = id(99);
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.pid += 1;
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.start_ticks += 1;
    changes.push(changed);
    let mut changed = original.clone();
    changed.runtime.activation = id(99);
    changes.push(changed);
    let mut changed = original.clone();
    changed.connection = id(99);
    changes.push(changed);
    for mut scope in changes {
        scope.server_nonce = Some(id(24));
        let mut client = Session::new(original.clone(), OperationId(id(23))).unwrap();
        let frame = Frame {
            scope,
            sequence: 0,
            operation: OperationId(id(23)),
            message: Message::Ready,
        };
        assert_eq!(client.accept_ready(&frame), Err(ProtocolError::WrongScope));
        assert_eq!(
            client.begin(OperationId(id(30)), Command::Observe),
            Err(ProtocolError::Closed)
        );
    }
}

#[test]
fn stale_duplicate_wrong_digest_and_wrong_operation_cannot_complete() {
    let mut client = session();
    let first = client.begin(OperationId(id(30)), Command::Observe).unwrap();
    let first_reply = response(&first, Reply::Observed(facts()));
    client.complete(&first_reply).unwrap();
    assert!(client.complete(&first_reply).is_err());
    let second = client
        .begin(OperationId(id(31)), Command::InsertAfter(insertion()))
        .unwrap();
    assert_eq!(
        client.complete(&first_reply),
        Err(ProtocolError::WrongResponse)
    );
    let proper = response(&second, inserted());
    let mut wrong = proper.clone();
    wrong.operation = OperationId(id(30));
    assert_eq!(client.complete(&wrong), Err(ProtocolError::WrongResponse));
    let mut wrong = proper.clone();
    wrong.sequence += 1;
    assert_eq!(client.complete(&wrong), Err(ProtocolError::WrongResponse));
    let mut wrong = proper.clone();
    if let Message::Response { request_sha256, .. } = &mut wrong.message {
        request_sha256[0] ^= 1;
    }
    assert_eq!(client.complete(&wrong), Err(ProtocolError::WrongResponse));
    let mut wrong = proper.clone();
    wrong.scope.connection = id(90);
    assert_eq!(client.complete(&wrong), Err(ProtocolError::WrongScope));
    assert_eq!(
        client.begin(OperationId(id(32)), Command::Observe),
        Err(ProtocolError::Busy)
    );
    assert_eq!(client.complete(&proper).unwrap(), inserted());
}

#[test]
fn insertion_success_requires_exact_target_and_only_permitted_order_change() {
    let mut client = session();
    let request = client
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    for (target, after_order) in [
        (
            PageKey {
                document: id(99),
                page: id(4),
            },
            vec![id(1), id(2), id(4), id(3)],
        ),
        (
            PageKey {
                document: id(10),
                page: id(5),
            },
            vec![id(1), id(2), id(5), id(3)],
        ),
        (
            PageKey {
                document: id(10),
                page: id(4),
            },
            vec![id(1), id(4), id(2), id(3)],
        ),
        (
            PageKey {
                document: id(10),
                page: id(4),
            },
            vec![id(1), id(2), id(4), id(3), id(5)],
        ),
    ] {
        assert_eq!(
            client.complete(&response(
                &request,
                Reply::InsertionObserved {
                    target,
                    after_order
                }
            )),
            Err(ProtocolError::WrongResponse)
        );
    }
    assert_eq!(
        client.complete(&response(&request, Reply::Observed(facts()))),
        Err(ProtocolError::WrongResponse)
    );
    assert!(
        matches!(client.close(), LostRequest::Indeterminate { operation: OperationId(value), .. } if value == id(30))
    );
    assert!(client.complete(&response(&request, inserted())).is_err());
}

#[test]
fn partial_or_zero_write_loss_is_indeterminate_and_read_loss_is_not_mutation() {
    let mut client = session();
    let request = client
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    let expected = LostRequest::Indeterminate {
        operation: request.operation,
        request_sha256: request.fingerprint().unwrap(),
    };
    assert_eq!(client.close(), expected);
    assert_eq!(
        client.close(),
        expected,
        "closing twice must retain unresolved mutation"
    );
    assert_eq!(
        client.begin(OperationId(id(31)), Command::InsertAfter(insertion())),
        Err(ProtocolError::Closed)
    );
    let mut client = session();
    client.begin(OperationId(id(30)), Command::Observe).unwrap();
    assert_eq!(client.close(), LostRequest::NoPendingMutation);
}

#[test]
fn all_reply_variants_roundtrip_without_creating_operational_authority() {
    let request = session()
        .begin(OperationId(id(30)), Command::Observe)
        .unwrap();
    for reply in [
        Reply::Observed(facts()),
        inserted(),
        Reply::Reconciled {
            current: facts(),
            target_present: false,
        },
        Reply::Indeterminate,
        Reply::Rejected(Rejection::Unsupported),
        Reply::Rejected(Rejection::BeforeDispatch),
        Reply::Rejected(Rejection::ExecutorBeforeMutation),
        Reply::Rejected(Rejection::UnknownIdentity),
        Reply::Rejected(Rejection::Capacity),
    ] {
        let frame = response(&request, reply);
        assert_eq!(Frame::decode(&frame.encode().unwrap()[4..]).unwrap(), frame);
    }
}

#[test]
fn rejects_creation_whose_after_order_cannot_be_represented() {
    let order: Vec<_> = (1..=MAX_PAGES as u32).map(id).collect();
    let source = ReaderFacts::new(
        PageKey {
            document: id(9000),
            page: id(2),
        },
        order,
    )
    .unwrap();
    let mut client = session();
    let value = InsertAfter {
        source,
        target: id(8000),
    };
    assert_eq!(
        client.begin(OperationId(id(30)), Command::InsertAfter(value.clone())),
        Err(ProtocolError::InvalidOrder)
    );
    assert!(
        client
            .begin(OperationId(id(30)), Command::Reconcile(value))
            .is_ok()
    );
}

#[test]
fn many_requests_have_monotonic_sequences_and_no_live_history_growth() {
    let mut client = session();
    for n in 1..=10_000 {
        let request = client
            .begin(OperationId(id(n + 100)), Command::Observe)
            .unwrap();
        assert_eq!(request.sequence, u64::from(n));
        client
            .complete(&response(&request, Reply::Observed(facts())))
            .unwrap();
    }
}

#[test]
fn explicit_unknown_mutation_is_sticky_and_cannot_be_retried() {
    let mut client = session();
    let request = client
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    assert_eq!(
        client
            .complete(&response(&request, Reply::Indeterminate))
            .unwrap(),
        Reply::Indeterminate
    );
    let expected = LostRequest::Indeterminate {
        operation: request.operation,
        request_sha256: request.fingerprint().unwrap(),
    };
    assert_eq!(client.close(), expected);
    assert_eq!(client.close(), expected);
    assert_eq!(
        client.begin(request.operation, Command::InsertAfter(insertion())),
        Err(ProtocolError::Closed)
    );
    assert_eq!(
        client.complete(&response(
            &request,
            Reply::Rejected(Rejection::BeforeDispatch)
        )),
        Err(ProtocolError::Closed)
    );
}

#[test]
fn fresh_server_nonce_prevents_old_reply_even_if_caller_reuses_its_nonce() {
    let mut old = session();
    let old_request = old
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    let mut fresh = Session::new(scope(), OperationId(id(23))).unwrap();
    let hello = fresh.hello().unwrap();
    assert_eq!(Frame::decode(&hello.encode().unwrap()[4..]).unwrap(), hello);
    let mut ready = hello;
    ready.message = Message::Ready;
    assert_eq!(ready.encode(), Err(ProtocolError::InvalidIdentity));
    assert_eq!(
        fresh.accept_ready(&ready),
        Err(ProtocolError::InvalidIdentity)
    );
    ready.scope.server_nonce = Some(id(25));
    assert_eq!(Frame::decode(&ready.encode().unwrap()[4..]).unwrap(), ready);
    fresh.accept_ready(&ready).unwrap();
    let request = fresh
        .begin(OperationId(id(30)), Command::InsertAfter(insertion()))
        .unwrap();
    assert_eq!(
        fresh.complete(&response(&old_request, inserted())),
        Err(ProtocolError::WrongScope)
    );
    assert_eq!(
        fresh.complete(&response(&request, inserted())).unwrap(),
        inserted()
    );
    assert_eq!(fresh.close(), LostRequest::NoPendingMutation);
}

#[test]
fn selection_is_present_current_or_immediate_next_never_insertion_shaped() {
    for target in [id(2), id(3)] {
        for command in [
            Command::SelectAdjacent(SelectAdjacent {
                expected: facts(),
                target,
            }),
            Command::ReconcileSelection(SelectAdjacent {
                expected: facts(),
                target,
            }),
        ] {
            let frame = session().begin(OperationId(id(30)), command).unwrap();
            let bytes = frame.encode().unwrap();
            assert_eq!(Frame::decode(&bytes[4..]).unwrap(), frame);
        }
    }
    for target in [id(1), id(4)] {
        assert_eq!(
            session().begin(
                OperationId(id(30)),
                Command::SelectAdjacent(SelectAdjacent {
                    expected: facts(),
                    target
                })
            ),
            Err(ProtocolError::InvalidOrder)
        );
    }
}
#[test]
fn selection_response_requires_original_target_and_unchanged_order() {
    for target in [id(2), id(3)] {
        let mut s = session();
        let request = s
            .begin(
                OperationId(id(30)),
                Command::SelectAdjacent(SelectAdjacent {
                    expected: facts(),
                    target,
                }),
            )
            .unwrap();
        for wrong in [
            Reply::Observed(facts()),
            inserted(),
            Reply::TargetObserved(
                ReaderFacts::new(
                    PageKey {
                        document: id(11),
                        page: target,
                    },
                    facts().order().to_vec(),
                )
                .unwrap(),
            ),
            Reply::TargetObserved(
                ReaderFacts::new(
                    PageKey {
                        document: id(10),
                        page: id(1),
                    },
                    facts().order().to_vec(),
                )
                .unwrap(),
            ),
            Reply::TargetObserved(
                ReaderFacts::new(
                    PageKey {
                        document: id(10),
                        page: target,
                    },
                    vec![id(2), id(3), id(1)],
                )
                .unwrap(),
            ),
        ] {
            assert_eq!(
                s.complete(&response(&request, wrong)),
                Err(ProtocolError::WrongResponse)
            );
        }
        let selected = Reply::TargetObserved(
            ReaderFacts::new(
                PageKey {
                    document: id(10),
                    page: target,
                },
                facts().order().to_vec(),
            )
            .unwrap(),
        );
        assert_eq!(
            s.complete(&response(&request, selected.clone())),
            Ok(selected)
        );
        assert_eq!(s.close(), LostRequest::NoPendingMutation);
    }
}
#[test]
fn uncertain_selection_keeps_original_digest_across_repeated_close() {
    for explicit in [false, true] {
        let mut s = session();
        let request = s
            .begin(
                OperationId(id(30)),
                Command::SelectAdjacent(SelectAdjacent {
                    expected: facts(),
                    target: id(3),
                }),
            )
            .unwrap();
        if explicit {
            assert_eq!(
                s.complete(&response(&request, Reply::Indeterminate)),
                Ok(Reply::Indeterminate)
            );
        }
        let expected = LostRequest::Indeterminate {
            operation: request.operation,
            request_sha256: request.fingerprint().unwrap(),
        };
        assert_eq!(s.close(), expected);
        assert_eq!(s.close(), expected);
        assert_eq!(
            s.begin(OperationId(id(31)), Command::Observe),
            Err(ProtocolError::Closed)
        );
    }
}
#[test]
fn selection_reconciliation_is_read_only_and_checks_actual_presence() {
    let mut s = session();
    let request = s
        .begin(
            OperationId(id(30)),
            Command::ReconcileSelection(SelectAdjacent {
                expected: facts(),
                target: id(3),
            }),
        )
        .unwrap();
    assert_eq!(
        s.complete(&response(
            &request,
            Reply::Reconciled {
                current: facts(),
                target_present: true
            }
        )),
        Err(ProtocolError::WrongResponse)
    );
    assert_eq!(
        s.complete(&response(
            &request,
            Reply::SelectionReconciled {
                current: facts(),
                target_present: false
            }
        )),
        Err(ProtocolError::WrongResponse)
    );
    let reply = Reply::SelectionReconciled {
        current: facts(),
        target_present: true,
    };
    assert_eq!(s.complete(&response(&request, reply.clone())), Ok(reply));
    assert_eq!(s.close(), LostRequest::NoPendingMutation);
}
