//! Owned interoperability vectors; no connection or native dispatch.
#![cfg(feature = "native-adapter")]
use remarkable_open_sdk::native_adapter::*;
use remarkable_open_sdk::{OperationId, PageKey, Uuid};
use std::{fs, path::PathBuf};
#[path = "support/resident_capture.rs"]
mod capture_support;

fn id(n: u32) -> Uuid {
    Uuid::parse(&format!("00000000-0000-0000-0000-{n:012x}")).unwrap()
}
#[test]
#[ignore = "explicit Rust/Qt interoperability corpus export; requires a fresh output directory"]
fn export_vectors() -> Result<(), Box<dyn std::error::Error>> {
    let path = PathBuf::from(
        std::env::var_os("RSDK_WIRE_VECTORS")
            .ok_or("fresh RSDK_WIRE_VECTORS directory required")?,
    );
    fs::create_dir(&path)?; // Never overwrite an earlier corpus.
    let mut scope = ConnectionIdentity {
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
    };
    let mut frames = vec![Frame {
        scope: scope.clone(),
        sequence: 0,
        operation: OperationId(id(23)),
        message: Message::Hello,
    }];
    scope.server_nonce = Some(id(24));
    frames.push(Frame {
        scope: scope.clone(),
        sequence: 0,
        operation: OperationId(id(23)),
        message: Message::Ready,
    });
    let facts = ReaderFacts::new(
        PageKey {
            document: id(10),
            page: id(2),
        },
        vec![id(1), id(2), id(3)],
    )
    .unwrap();
    let insertion = InsertAfter {
        source: facts.clone(),
        target: id(4),
    };
    for command in [
        Command::Observe,
        Command::InsertAfter(insertion.clone()),
        Command::Reconcile(insertion),
        Command::SelectAdjacent(SelectAdjacent {
            expected: facts.clone(),
            target: id(3),
        }),
        Command::ReconcileSelection(SelectAdjacent {
            expected: facts.clone(),
            target: id(3),
        }),
    ] {
        frames.push(Frame {
            scope: scope.clone(),
            sequence: 1,
            operation: OperationId(id(30)),
            message: Message::Request(command),
        });
    }
    let digest = frames[3].fingerprint().unwrap();
    for reply in [
        Reply::Observed(facts.clone()),
        Reply::InsertionObserved {
            target: PageKey {
                document: id(10),
                page: id(4),
            },
            after_order: vec![id(1), id(2), id(4), id(3)],
        },
        Reply::Reconciled {
            current: facts.clone(),
            target_present: false,
        },
        Reply::Rejected(Rejection::Unsupported),
        Reply::Rejected(Rejection::BeforeDispatch),
        Reply::Rejected(Rejection::ExecutorBeforeMutation),
        Reply::Rejected(Rejection::UnknownIdentity),
        Reply::Rejected(Rejection::Capacity),
        Reply::Indeterminate,
        Reply::TargetObserved(
            ReaderFacts::new(
                PageKey {
                    document: id(10),
                    page: id(3),
                },
                facts.order().to_vec(),
            )
            .unwrap(),
        ),
        Reply::SelectionReconciled {
            current: facts.clone(),
            target_present: true,
        },
    ] {
        frames.push(Frame {
            scope: scope.clone(),
            sequence: 1,
            operation: OperationId(id(30)),
            message: Message::Response {
                request_sha256: digest,
                reply,
            },
        });
    }
    let capture_request = Frame {
        scope: scope.clone(),
        sequence: 1,
        operation: OperationId(id(31)),
        message: Message::Request(Command::CaptureSource(facts.clone())),
    };
    let captured = capture_support::capture(facts, 160, 120);
    frames.push(capture_request.clone());
    frames.push(Frame {
        message: Message::Response {
            request_sha256: capture_request.fingerprint().unwrap(),
            reply: Reply::Captured(captured),
        },
        ..capture_request
    });
    let mut large = frames[19].clone();
    let Message::Response { reply, .. } = &mut large.message else {
        unreachable!()
    };
    let Reply::Captured(previous) = reply else {
        unreachable!()
    };
    *reply = Reply::Captured(capture_support::capture(
        previous.before().clone(),
        480,
        480,
    ));
    frames.push(large);
    let visual_request = Frame {
        message: Message::Request(Command::CaptureVisual),
        ..frames[18].clone()
    };
    let Reply::Captured(source) = (match &frames[19].message {
        Message::Response { reply, .. } => reply,
        _ => unreachable!(),
    }) else {
        unreachable!()
    };
    let visual = HistoricalVisual::new(
        source.dimensions(),
        source.device_pixel_ratio(),
        source.png().to_vec(),
        source.sha256(),
    )
    .unwrap();
    frames.push(visual_request.clone());
    frames.push(Frame {
        message: Message::Response {
            request_sha256: visual_request.fingerprint().unwrap(),
            reply: Reply::VisualCaptured(visual),
        },
        ..visual_request
    });
    let draft = OperationId(id(36));
    let binding = DraftBinding {
        page: PageKey {
            document: id(10),
            page: id(2),
        },
        key_combination: 0x05000004,
        commit: "\n".into(),
        before: "Title\n\n".into(),
        after: "Q: 24 / 6\nA: 4".into(),
    };
    let submitted = Reply::DraftSubmitted {
        draft,
        revision: 7,
        text: "\u{feff}double 🙂\n".into(),
    };
    let span = TextSpan {
        page: PageKey {
            document: id(10),
            page: id(2),
        },
        before: "Title\n\n".into(),
        after: "Existing exchange".into(),
        text: "✓".into(),
    };
    for (command, reply) in [
        (Command::WaitForDraft(binding.clone()), submitted.clone()),
        (
            Command::AcknowledgeDraft {
                draft,
                retained: true,
            },
            Reply::DraftCleared,
        ),
        (
            Command::AcknowledgeDraft {
                draft,
                retained: false,
            },
            Reply::DraftPreserved,
        ),
        (Command::InsertText(span.clone()), Reply::TextInserted),
        (Command::RemoveText(span), Reply::TextRemoved),
        (
            Command::WaitForDraftOrReplacement {
                binding: DraftBinding {
                    page: PageKey {
                        document: id(10),
                        page: id(2),
                    },
                    key_combination: 0x05000004,
                    commit: "\n".into(),
                    before: "Title\n\n".into(),
                    after: format!("{}Q: café🙂\nA: 4", "é".repeat(128)),
                },
                // The prefix is 259 UTF-8 bytes. The replaced text is nine bytes.
                span: 259..268,
            },
            Reply::ReplacementSubmitted {
                submission: OperationId(id(37)),
                revision: 8,
                text: "caffè ☕".into(),
            },
        ),
        (
            Command::WaitForDraftWithProgress(binding.clone()),
            submitted.clone(),
        ),
        (Command::WaitForDraftWithHint(binding), submitted),
    ] {
        let request = Frame {
            scope: frames[1].scope.clone(),
            sequence: frames.len() as u64,
            operation: OperationId(id(100 + frames.len() as u32)),
            message: Message::Request(command),
        };
        frames.push(request.clone());
        frames.push(Frame {
            message: Message::Response {
                request_sha256: request.fingerprint().unwrap(),
                reply,
            },
            ..request
        });
    }
    let plain = frames[23].encode().unwrap();
    assert_eq!(plain[207], 10);
    // Both opt-ins accept the same binding, even when its key cannot show the hint.
    for (index, kind) in [(35, 17), (37, 18)] {
        let mut opted_in = frames[index].encode().unwrap();
        assert_eq!(opted_in[207], kind);
        assert_eq!(opted_in[208..], plain[208..]);
        opted_in[8..10].copy_from_slice(&3u16.to_be_bytes());
        assert!(HistoricalFrame::decode(&opted_in).is_err());
    }
    for (index, frame) in frames.iter().enumerate() {
        let bytes = frame.encode().unwrap();
        assert_eq!(Frame::decode(&bytes[4..]).unwrap(), *frame);
        fs::write(path.join(format!("{index:02}.bin")), bytes)?;
        fs::write(
            path.join(format!("{index:02}.sha256")),
            frame.fingerprint().unwrap(),
        )?;
    }
    println!("{} canonical Rust vectors written", frames.len());
    Ok(())
}
