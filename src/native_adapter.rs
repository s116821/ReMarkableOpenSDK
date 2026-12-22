//! Resident protocol primitives. No runtime activation or qualified native Platform.
//!
//! Decoded facts are peer assertions, not operational leases. The endpoint must
//! independently check peer credentials and the approved runtime profile.
use crate::{OperationId, PageKey, Uuid};
use sha2::{Digest, Sha256};
use std::collections::HashSet;
use std::ops::Range;

#[cfg(target_os = "linux")]
pub mod transport;

mod capture;
pub use capture::{
    CAPTURE_PROCEDURE, HistoricalCapture, HistoricalVisual, MAX_CAPTURE_PIXELS, MAX_CAPTURE_PNG,
    VISUAL_PROCEDURE,
};

pub const PROTOCOL_REVISION: u16 = 4;
pub const MAX_FRAME: usize = 65_536;
/// Largest payload; only source/visual image replies may exceed MAX_FRAME.
pub const MAX_CAPTURE_FRAME: usize = MAX_CAPTURE_PNG + MAX_FRAME;
pub const MAX_PAGES: usize = 2_048;
/// Maximum original order admitted for insertion by the supervised Qt editor.
pub const MAX_EDITOR_ORIGINAL_PAGES: usize = 256;
/// Maximum editor capture order, including the page added by an insertion.
pub const MAX_EDITOR_CAPTURE_PAGES: usize = MAX_EDITOR_ORIGINAL_PAGES + 1;
const MAX_LEGACY_CAPTURE_PAGES: usize = 17;
const MAGIC: &[u8; 4] = b"RSDK";

/// One-use launch admission for an independently verified native artifact.
/// Encoding does not create a file, launch a process, or grant native capability.
/// The supervisor must create an owned mode0700 activation directory and a
/// new mode0600 admission.bin, and must remain the adapter process's direct
/// parent and authenticated socket peer. Never erase admission.consumed to retry.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ActivationAdmission {
    pub profile_sha256: [u8; 32],
    pub executable_sha256: [u8; 32],
    pub adapter_sha256: [u8; 32],
    pub boot: Uuid,
    pub activation: Uuid,
    pub supervisor_uid: u32,
    pub supervisor_pid: u32,
    pub supervisor_start_ticks: u64,
    /// Absolute Linux CLOCK_BOOTTIME milliseconds, not wall-clock time.
    pub expires_boot_ms: u64,
    pub operation_budget_ms: u32,
}
impl ActivationAdmission {
    /// Canonical 168-byte bootstrap record. The endpoint independently checks
    /// the same bound at consumption; this caller-supplied clock is not proof.
    pub fn encode(&self, now_boot_ms: u64) -> Result<[u8; 168]> {
        if self.profile_sha256 == [0; 32]
            || self.executable_sha256 == [0; 32]
            || self.adapter_sha256 == [0; 32]
            || self.supervisor_pid <= 1
            || self.supervisor_start_ticks == 0
            || now_boot_ms == 0
            || self.expires_boot_ms <= now_boot_ms
            || self.expires_boot_ms - now_boot_ms > 60_000
            || !(1..=30_000).contains(&self.operation_budget_ms)
        {
            return Err(ProtocolError::InvalidIdentity);
        }
        let mut bytes = [0; 168];
        bytes[..8].copy_from_slice(b"RSDKACT1");
        bytes[8..40].copy_from_slice(&self.profile_sha256);
        bytes[40..72].copy_from_slice(&self.executable_sha256);
        bytes[72..104].copy_from_slice(&self.adapter_sha256);
        bytes[104..120].copy_from_slice(self.boot.as_bytes());
        bytes[120..136].copy_from_slice(self.activation.as_bytes());
        bytes[136..140].copy_from_slice(&self.supervisor_uid.to_be_bytes());
        bytes[140..144].copy_from_slice(&self.supervisor_pid.to_be_bytes());
        bytes[144..152].copy_from_slice(&self.supervisor_start_ticks.to_be_bytes());
        bytes[152..160].copy_from_slice(&self.expires_boot_ms.to_be_bytes());
        bytes[160..164].copy_from_slice(&self.operation_budget_ms.to_be_bytes());
        Ok(bytes)
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum ProtocolError {
    Malformed,
    TooLarge,
    UnsupportedVersion,
    InvalidIdentity,
    InvalidOrder,
    InvalidImage,
    WrongScope,
    WrongResponse,
    Busy,
    Closed,
    SequenceExhausted,
}
type Result<T> = std::result::Result<T, ProtocolError>;

/// Supplied by the supervisor after checking the actual runtime and payload.
/// Protocol equality alone does not establish these assertions.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct RuntimeIdentity {
    pub profile_sha256: [u8; 32],
    pub executable_sha256: [u8; 32],
    pub adapter_sha256: [u8; 32],
    pub boot: Uuid,
    pub pid: u32,
    pub start_ticks: u64,
    pub activation: Uuid,
}
impl RuntimeIdentity {
    fn validate(&self) -> Result<()> {
        if self.pid == 0
            || self.start_ticks == 0
            || self.profile_sha256 == [0; 32]
            || self.executable_sha256 == [0; 32]
            || self.adapter_sha256 == [0; 32]
        {
            return Err(ProtocolError::InvalidIdentity);
        }
        Ok(())
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ConnectionIdentity {
    pub runtime: RuntimeIdentity,
    /// Fresh caller OS nonce; never reuse after reconnect, including same PID.
    pub connection: Uuid,
    /// Absent only in Hello; generated freshly by the endpoint for Ready.
    pub server_nonce: Option<Uuid>,
}

/// Historical actual-Reader identity and observed order; no content revision,
/// input epoch, persistence or current ownership is implied.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ReaderFacts {
    page: PageKey,
    order: Vec<Uuid>,
}
impl ReaderFacts {
    pub fn new(page: PageKey, order: Vec<Uuid>) -> Result<Self> {
        validate_order(&order)?;
        if !order.contains(&page.page) {
            return Err(ProtocolError::InvalidOrder);
        }
        Ok(Self { page, order })
    }
    pub fn page(&self) -> PageKey {
        self.page
    }
    pub fn order(&self) -> &[Uuid] {
        &self.order
    }
}

/// Immutable expected relation. The native executor must check this again in
/// the original insertion critical section, including target absence from the
/// full native tree (not only active order). Construction grants no admission.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct InsertAfter {
    pub source: ReaderFacts,
    pub target: Uuid,
}
impl InsertAfter {
    fn validate(&self) -> Result<()> {
        if self.source.order.contains(&self.target) {
            return Err(ProtocolError::InvalidOrder);
        }
        Ok(())
    }
    pub fn expected_after_order(&self) -> Vec<Uuid> {
        let mut order = self.source.order.clone();
        // ReaderFacts construction/decoding proves exactly one source in order.
        let position = order
            .iter()
            .position(|id| *id == self.source.page.page)
            .unwrap();
        order.insert(position + 1, self.target);
        order
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SelectAdjacent {
    /// Historical expected current page/order; the executor must rejoin freshly.
    pub expected: ReaderFacts,
    /// Existing current page or its immediate successor. Never a new page ID.
    pub target: Uuid,
}
impl SelectAdjacent {
    fn validate(&self) -> Result<()> {
        let position = self
            .expected
            .order
            .iter()
            .position(|id| *id == self.expected.page.page)
            .ok_or(ProtocolError::InvalidOrder)?;
        if self.target != self.expected.page.page
            && self.expected.order.get(position + 1) != Some(&self.target)
        {
            return Err(ProtocolError::InvalidOrder);
        }
        Ok(())
    }
}

/// Saved conversation context and the deliberate action that submits a draft.
#[derive(Clone, PartialEq, Eq)]
pub struct DraftBinding {
    pub page: PageKey,
    pub key_combination: u32,
    pub commit: String,
    pub before: String,
    pub after: String,
}
impl DraftBinding {
    fn validate(&self) -> Result<()> {
        if self.key_combination > i32::MAX as u32
            || (self.key_combination == 0 && self.commit.is_empty())
            || self.before.is_empty()
            || [&self.commit, &self.before, &self.after]
                .iter()
                .any(|text| text.contains('\0'))
        {
            return Err(ProtocolError::Malformed);
        }
        if self.commit.len() > 32 || self.before.len().saturating_add(self.after.len()) > 60_000 {
            return Err(ProtocolError::TooLarge);
        }
        Ok(())
    }

    fn replaced_text(&self, span: &Range<u16>) -> Result<&str> {
        self.after
            .get(usize::from(span.start)..usize::from(span.end))
            .filter(|text| span.start != 0 && !text.trim().is_empty())
            .ok_or(ProtocolError::Malformed)
    }
}
impl std::fmt::Debug for DraftBinding {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("DraftBinding")
            .field("page", &self.page)
            .field("key_combination", &self.key_combination)
            .finish_non_exhaustive()
    }
}
/// One plain-text span between two exact strings on the selected page.
#[derive(Clone, PartialEq, Eq)]
pub struct TextSpan {
    pub page: PageKey,
    pub before: String,
    pub after: String,
    pub text: String,
}
/// The existing insertion API uses the same span as removal.
pub use TextSpan as TextInsertion;

impl TextSpan {
    fn validate(&self) -> Result<()> {
        if self.before.is_empty()
            || self.text.trim().is_empty()
            || [&self.before, &self.after, &self.text]
                .iter()
                .any(|text| text.contains('\0'))
        {
            return Err(ProtocolError::Malformed);
        }
        if self.text.len() > 16_384
            || self
                .before
                .len()
                .saturating_add(self.after.len())
                .saturating_add(self.text.len())
                > 60_000
        {
            return Err(ProtocolError::TooLarge);
        }
        Ok(())
    }
}
impl std::fmt::Debug for TextSpan {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("TextSpan")
            .field("page", &self.page)
            .finish_non_exhaustive()
    }
}

fn validate_submitted_draft(revision: u32, text: &str) -> Result<()> {
    if revision > i32::MAX as u32 || text.contains('\0') || text.trim().is_empty() {
        return Err(ProtocolError::Malformed);
    }
    if text.len() > 4096 {
        return Err(ProtocolError::TooLarge);
    }
    Ok(())
}

const MAX_INK_RECTS: usize = 512;

/// Whole ink bounds in the 1404 by 1872 portrait raster, with exclusive ends.
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct InkRect {
    pub x: u16,
    pub y: u16,
    pub width: u16,
    pub height: u16,
}

impl std::fmt::Debug for InkRect {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("InkRect").finish_non_exhaustive()
    }
}

impl InkRect {
    fn right(self) -> u32 {
        u32::from(self.x) + u32::from(self.width)
    }

    fn bottom(self) -> u32 {
        u32::from(self.y) + u32::from(self.height)
    }

    fn validate(self) -> Result<()> {
        if self.width == 0 || self.height == 0 || self.right() > 1404 || self.bottom() > 1872 {
            return Err(ProtocolError::Malformed);
        }
        Ok(())
    }

    fn intersects(self, other: Self) -> bool {
        u32::from(self.x) < other.right()
            && u32::from(other.x) < self.right()
            && u32::from(self.y) < other.bottom()
            && u32::from(other.y) < self.bottom()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Command {
    /// Explicit development ordinary Reader close. Not save completion.
    #[cfg(feature = "development-native-close")]
    CloseOrdinary(ReaderFacts),
    /// Explicit diagnostic fixture reopen only after sampled closure; no production open API.
    #[cfg(feature = "development-native-close")]
    ReopenFixture(ReaderFacts),
    /// Fresh sampled closed UI, not a storage fence.
    #[cfg(feature = "development-native-close")]
    ObserveClosed,

    Observe,
    /// Read-only window pixels; no Reader facts or page/write authority.
    CaptureVisual,
    /// Read-only capture bracketed by two full-order source samples.
    CaptureSource(ReaderFacts),
    /// Observe whole ink bounds on the immediately preceding page in the same document.
    InspectPreviousInk {
        selected: PageKey,
        previous: Uuid,
        region: InkRect,
    },
    /// Show transient progress on the active editor for this page.
    ShowPending(PageKey),
    InsertAfter(InsertAfter),
    /// Read-only; target presence cannot by itself establish attribution.
    Reconcile(InsertAfter),
    SelectAdjacent(SelectAdjacent),
    /// Read-only correspondence for the exact original present-target request.
    /// Presence/current selection cannot settle an uncertain effect.
    ReconcileSelection(SelectAdjacent),
    InsertText(TextInsertion),
    /// Remove exactly this span from the live field. The caller owns edit eligibility.
    RemoveText(TextSpan),
    WaitForDraft(DraftBinding),
    /// Wait for an ordinary draft with optional temporary editor progress.
    WaitForDraftWithProgress(DraftBinding),
    /// Wait for an ordinary draft with an optional submission hint.
    WaitForDraftWithHint(DraftBinding),
    /// Also accept an edit to one known span in `binding.after`.
    /// The half-open UTF-8 byte range must leave an unchanged prefix in the suffix.
    WaitForDraftOrReplacement {
        binding: DraftBinding,
        span: Range<u16>,
    },
    AcknowledgeDraft {
        draft: OperationId,
        retained: bool,
    },
}
impl Command {
    pub fn is_effectful(&self) -> bool {
        #[cfg(feature = "development-native-close")]
        if matches!(self, Self::CloseOrdinary(_) | Self::ReopenFixture(_)) {
            return true;
        }
        matches!(
            self,
            Self::InsertAfter(_)
                | Self::SelectAdjacent(_)
                | Self::InsertText(_)
                | Self::RemoveText(_)
                | Self::AcknowledgeDraft { retained: true, .. }
        )
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Rejection {
    Unsupported,
    BeforeDispatch,
    ExecutorBeforeMutation,
    UnknownIdentity,
    Capacity,
}

#[derive(Clone, PartialEq, Eq)]
pub enum Reply {
    #[cfg(feature = "development-native-close")]
    OrdinaryCloseDispatched,
    #[cfg(feature = "development-native-close")]
    FixtureReopenDispatched,
    #[cfg(feature = "development-native-close")]
    ClosedObserved,

    Observed(ReaderFacts),
    Captured(HistoricalCapture),
    VisualCaptured(HistoricalVisual),
    /// Historical whole ink bounds. This observation grants no authority to edit.
    PreviousInk(Vec<InkRect>),
    PendingShown,
    /// Attributed native forward plus exact after-order, NOT durable commit.
    InsertionObserved {
        target: PageKey,
        after_order: Vec<Uuid>,
    },
    Reconciled {
        current: ReaderFacts,
        target_present: bool,
    },
    Rejected(Rejection),
    Indeterminate,
    /// Fresh joined selected-page evidence, never a capture/write lease.
    TargetObserved(ReaderFacts),
    SelectionReconciled {
        current: ReaderFacts,
        target_present: bool,
    },
    DraftSubmitted {
        draft: OperationId,
        revision: u32,
        text: String,
    },
    /// The user submitted an edit in place. This ID never authorizes a clear.
    ReplacementSubmitted {
        submission: OperationId,
        revision: u32,
        text: String,
    },
    DraftPreserved,
    DraftCleared,
    /// Exact live edit confirmed. Disk persistence requires separate evidence.
    TextInserted,
    /// Exact live removal confirmed. Disk persistence requires separate evidence.
    TextRemoved,
}

impl std::fmt::Debug for Reply {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            #[cfg(feature = "development-native-close")]
            Self::OrdinaryCloseDispatched => f.write_str("OrdinaryCloseDispatched"),
            #[cfg(feature = "development-native-close")]
            Self::FixtureReopenDispatched => f.write_str("FixtureReopenDispatched"),
            #[cfg(feature = "development-native-close")]
            Self::ClosedObserved => f.write_str("ClosedObserved"),
            Self::Observed(facts) => f.debug_tuple("Observed").field(facts).finish(),
            Self::Captured(capture) => f.debug_tuple("Captured").field(capture).finish(),
            Self::VisualCaptured(capture) => {
                f.debug_tuple("VisualCaptured").field(capture).finish()
            }
            Self::PreviousInk(rects) => f.debug_tuple("PreviousInk").field(&rects.len()).finish(),
            Self::PendingShown => f.write_str("PendingShown"),
            Self::InsertionObserved {
                target,
                after_order,
            } => f
                .debug_struct("InsertionObserved")
                .field("target", target)
                .field("after_order", after_order)
                .finish(),
            Self::Reconciled {
                current,
                target_present,
            } => f
                .debug_struct("Reconciled")
                .field("current", current)
                .field("target_present", target_present)
                .finish(),
            Self::Rejected(reason) => f.debug_tuple("Rejected").field(reason).finish(),
            Self::Indeterminate => f.write_str("Indeterminate"),
            Self::TargetObserved(facts) => f.debug_tuple("TargetObserved").field(facts).finish(),
            Self::SelectionReconciled {
                current,
                target_present,
            } => f
                .debug_struct("SelectionReconciled")
                .field("current", current)
                .field("target_present", target_present)
                .finish(),
            Self::DraftSubmitted {
                draft, revision, ..
            } => f
                .debug_struct("DraftSubmitted")
                .field("draft", draft)
                .field("revision", revision)
                .finish_non_exhaustive(),
            Self::ReplacementSubmitted {
                submission,
                revision,
                ..
            } => f
                .debug_struct("ReplacementSubmitted")
                .field("submission", submission)
                .field("revision", revision)
                .finish_non_exhaustive(),
            Self::DraftPreserved => f.write_str("DraftPreserved"),
            Self::DraftCleared => f.write_str("DraftCleared"),
            Self::TextInserted => f.write_str("TextInserted"),
            Self::TextRemoved => f.write_str("TextRemoved"),
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Message {
    Hello,
    Ready,
    Request(Command),
    Response {
        request_sha256: [u8; 32],
        reply: Reply,
    },
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Frame {
    pub scope: ConnectionIdentity,
    pub sequence: u64,
    pub operation: OperationId,
    pub message: Message,
}

/// Read-only inspection of an original canonical journal frame.
///
/// Live transport remains revision 4 only. Historical fields are evidence, not
/// permission to replay a request. In particular, re-encoding `frame()` uses the
/// current protocol and must never replace `encoded()` or `fingerprint()` when
/// validating an original journal entry or its response correlation.
#[derive(Clone, PartialEq, Eq)]
pub struct HistoricalFrame {
    frame: Frame,
    revision: u16,
    bytes: Vec<u8>,
}
impl std::fmt::Debug for HistoricalFrame {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        // The original bytes bypass the command's text redaction.
        f.debug_struct("HistoricalFrame")
            .field("revision", &self.revision)
            .field("frame", &self.frame)
            .finish_non_exhaustive()
    }
}
impl HistoricalFrame {
    /// Decode a complete length-prefixed frame, retaining its original bytes.
    pub fn decode(bytes: &[u8]) -> Result<Self> {
        if bytes.len() > MAX_CAPTURE_FRAME + 4 {
            return Err(ProtocolError::TooLarge);
        }
        if bytes.len() < 10
            || u32::from_be_bytes(bytes[..4].try_into().unwrap()) as usize != bytes.len() - 4
        {
            return Err(ProtocolError::Malformed);
        }
        let revision = u16::from_be_bytes(bytes[8..10].try_into().unwrap());
        if !matches!(revision, 1 | 2 | 3 | PROTOCOL_REVISION) {
            return Err(ProtocolError::UnsupportedVersion);
        }
        let frame = Frame::decode_revision(&bytes[4..], revision)?;
        if frame.encode_revision(revision)? != bytes {
            return Err(ProtocolError::Malformed);
        }
        Ok(Self {
            frame,
            revision,
            bytes: bytes.to_vec(),
        })
    }
    pub fn frame(&self) -> &Frame {
        &self.frame
    }
    pub fn wire_revision(&self) -> u16 {
        self.revision
    }
    pub fn encoded(&self) -> &[u8] {
        &self.bytes
    }
    /// SHA256 of the original full length-prefixed bytes, without conversion.
    pub fn fingerprint(&self) -> [u8; 32] {
        Sha256::digest(&self.bytes).into()
    }
}

fn capture_order_limit(revision: u16) -> usize {
    if revision >= 4 {
        MAX_EDITOR_CAPTURE_PAGES
    } else {
        MAX_LEGACY_CAPTURE_PAGES
    }
}

fn validate_order(order: &[Uuid]) -> Result<()> {
    if order.is_empty()
        || order.len() > MAX_PAGES
        || order.iter().collect::<HashSet<_>>().len() != order.len()
    {
        return Err(ProtocolError::InvalidOrder);
    }
    Ok(())
}

impl Frame {
    /// Canonical encoding, including the four-byte length prefix.
    pub fn encode(&self) -> Result<Vec<u8>> {
        self.encode_revision(PROTOCOL_REVISION)
    }
    fn encode_revision(&self, revision: u16) -> Result<Vec<u8>> {
        if revision < 4
            && matches!(
                &self.message,
                Message::Request(
                    Command::CaptureVisual
                        | Command::InspectPreviousInk { .. }
                        | Command::ShowPending(_)
                ) | Message::Response {
                    reply: Reply::VisualCaptured(_) | Reply::PreviousInk(_) | Reply::PendingShown,
                    ..
                }
            )
        {
            return Err(ProtocolError::UnsupportedVersion);
        }
        if revision < 3
            && matches!(
                &self.message,
                Message::Request(Command::CaptureSource(_))
                    | Message::Response {
                        reply: Reply::Captured(_),
                        ..
                    }
            )
        {
            return Err(ProtocolError::UnsupportedVersion);
        }
        if revision == 1
            && matches!(
                &self.message,
                Message::Request(Command::SelectAdjacent(_) | Command::ReconcileSelection(_))
                    | Message::Response {
                        reply: Reply::TargetObserved(_) | Reply::SelectionReconciled { .. },
                        ..
                    }
            )
        {
            return Err(ProtocolError::UnsupportedVersion);
        }
        if revision < 4
            && matches!(
                &self.message,
                Message::Request(
                    Command::WaitForDraft(_)
                        | Command::WaitForDraftWithProgress(_)
                        | Command::WaitForDraftWithHint(_)
                        | Command::WaitForDraftOrReplacement { .. }
                        | Command::AcknowledgeDraft { .. }
                        | Command::InsertText(_)
                        | Command::RemoveText(_)
                ) | Message::Response {
                    reply: Reply::DraftSubmitted { .. }
                        | Reply::ReplacementSubmitted { .. }
                        | Reply::DraftPreserved
                        | Reply::DraftCleared
                        | Reply::TextInserted
                        | Reply::TextRemoved,
                    ..
                }
            )
        {
            return Err(ProtocolError::UnsupportedVersion);
        }
        self.scope.runtime.validate()?;
        if matches!(self.message, Message::Hello) != self.scope.server_nonce.is_none() {
            return Err(ProtocolError::InvalidIdentity);
        }
        if matches!(self.message, Message::Hello | Message::Ready) != (self.sequence == 0) {
            return Err(ProtocolError::Malformed);
        }
        let mut w = Writer(Vec::new());
        w.0.extend(MAGIC);
        w.u16(revision);
        let r = &self.scope.runtime;
        w.0.extend(r.profile_sha256);
        w.0.extend(r.executable_sha256);
        w.0.extend(r.adapter_sha256);
        w.uuid(r.boot);
        w.u32(r.pid);
        w.u64(r.start_ticks);
        w.uuid(r.activation);
        w.uuid(self.scope.connection);
        w.0.extend(self.scope.server_nonce.map_or([0; 16], |id| *id.as_bytes()));
        w.u64(self.sequence);
        w.uuid(self.operation.0);
        match &self.message {
            Message::Hello => w.u8(0),
            Message::Ready => w.u8(1),
            Message::Request(command) => {
                w.u8(2);
                match command {
                    #[cfg(feature = "development-native-close")]
                    Command::CloseOrdinary(expected) => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(7);
                        w.facts(expected);
                    }
                    #[cfg(feature = "development-native-close")]
                    Command::ReopenFixture(expected) => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(9);
                        w.facts(expected);
                    }
                    #[cfg(feature = "development-native-close")]
                    Command::ObserveClosed => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(8);
                    }
                    Command::Observe => w.u8(0),
                    Command::CaptureVisual => w.u8(6),
                    Command::ShowPending(page) => {
                        if page.document.as_bytes() == &[0; 16] || page.page.as_bytes() == &[0; 16]
                        {
                            return Err(ProtocolError::InvalidIdentity);
                        }
                        w.u8(16);
                        w.page(*page);
                    }
                    Command::InspectPreviousInk {
                        selected,
                        previous,
                        region,
                    } => {
                        if selected.page == *previous {
                            return Err(ProtocolError::InvalidIdentity);
                        }
                        w.u8(15);
                        w.page(*selected);
                        w.uuid(*previous);
                        w.ink_rect(*region)?;
                    }
                    Command::CaptureSource(expected) => {
                        if expected.order.len() > capture_order_limit(revision) {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        w.u8(5);
                        w.facts(expected);
                    }
                    Command::InsertAfter(value) | Command::Reconcile(value) => {
                        value.validate()?;
                        if matches!(command, Command::InsertAfter(_))
                            && value.source.order.len() == MAX_PAGES
                        {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        w.u8(if matches!(command, Command::InsertAfter(_)) {
                            1
                        } else {
                            2
                        });
                        w.facts(&value.source);
                        w.uuid(value.target);
                    }
                    Command::SelectAdjacent(value) | Command::ReconcileSelection(value) => {
                        value.validate()?;
                        w.u8(if matches!(command, Command::SelectAdjacent(_)) {
                            3
                        } else {
                            4
                        });
                        w.facts(&value.expected);
                        w.uuid(value.target);
                    }
                    Command::InsertText(span) | Command::RemoveText(span) => {
                        span.validate()?;
                        w.u8(if matches!(command, Command::RemoveText(_)) {
                            13
                        } else {
                            12
                        });
                        w.page(span.page);
                        w.text(&span.before);
                        w.text(&span.after);
                        w.text(&span.text);
                    }
                    Command::WaitForDraft(binding)
                    | Command::WaitForDraftWithProgress(binding)
                    | Command::WaitForDraftWithHint(binding)
                    | Command::WaitForDraftOrReplacement { binding, .. } => {
                        binding.validate()?;
                        let replacement = match command {
                            Command::WaitForDraftOrReplacement { span, .. } => Some(span),
                            _ => None,
                        };
                        w.u8(match command {
                            Command::WaitForDraftWithProgress(_) => 17,
                            Command::WaitForDraftWithHint(_) => 18,
                            Command::WaitForDraftOrReplacement { .. } => 14,
                            _ => 10,
                        });
                        w.page(binding.page);
                        w.u32(binding.key_combination);
                        w.text(&binding.commit);
                        w.text(&binding.before);
                        w.text(&binding.after);
                        if let Some(span) = replacement {
                            binding.replaced_text(span)?;
                            w.u16(span.start);
                            w.u16(span.end);
                        }
                    }
                    Command::AcknowledgeDraft { draft, retained } => {
                        w.u8(11);
                        w.uuid(draft.0);
                        w.u8(u8::from(*retained));
                    }
                }
            }
            Message::Response {
                request_sha256,
                reply,
            } => {
                w.u8(3);
                w.0.extend(request_sha256);
                match reply {
                    #[cfg(feature = "development-native-close")]
                    Reply::OrdinaryCloseDispatched => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(9);
                    }
                    #[cfg(feature = "development-native-close")]
                    Reply::FixtureReopenDispatched => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(11);
                    }
                    #[cfg(feature = "development-native-close")]
                    Reply::ClosedObserved => {
                        if revision < 4 {
                            return Err(ProtocolError::UnsupportedVersion);
                        }
                        w.u8(10);
                    }
                    Reply::Observed(facts) => {
                        w.u8(0);
                        w.facts(facts);
                    }
                    Reply::Captured(capture) => {
                        if capture.before().order().len() > capture_order_limit(revision) {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        w.u8(7);
                        w.facts(capture.before());
                        w.facts(capture.after());
                        w.u32(capture.dimensions()[0]);
                        w.u32(capture.dimensions()[1]);
                        w.u64(capture.device_pixel_ratio().to_bits());
                        w.u8(1); // rm2-reader-identity-full-order-png-v1
                        w.0.extend(capture.sha256());
                        w.u32(capture.png().len() as u32);
                        w.0.extend(capture.png());
                    }
                    Reply::VisualCaptured(capture) => {
                        w.u8(8);
                        w.u32(capture.dimensions()[0]);
                        w.u32(capture.dimensions()[1]);
                        w.u64(capture.device_pixel_ratio().to_bits());
                        w.u8(2); // rm2-window-visual-png-v1
                        w.0.extend(capture.sha256());
                        w.u32(capture.png().len() as u32);
                        w.0.extend(capture.png());
                    }
                    Reply::InsertionObserved {
                        target,
                        after_order,
                    } => {
                        validate_order(after_order)?;
                        if !after_order.contains(&target.page) {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        w.u8(1);
                        w.page(*target);
                        w.order(after_order);
                    }
                    Reply::Reconciled {
                        current,
                        target_present,
                    } => {
                        w.u8(2);
                        w.facts(current);
                        w.u8(u8::from(*target_present));
                    }
                    Reply::Rejected(reason) => {
                        w.u8(3);
                        w.u8(match reason {
                            Rejection::Unsupported => 0,
                            Rejection::BeforeDispatch => 1,
                            Rejection::ExecutorBeforeMutation => 2,
                            Rejection::UnknownIdentity => 3,
                            Rejection::Capacity => 4,
                        });
                    }
                    Reply::Indeterminate => w.u8(4),
                    Reply::TargetObserved(facts) => {
                        w.u8(5);
                        w.facts(facts);
                    }
                    Reply::SelectionReconciled {
                        current,
                        target_present,
                    } => {
                        w.u8(6);
                        w.facts(current);
                        w.u8(u8::from(*target_present));
                    }
                    Reply::DraftSubmitted {
                        draft,
                        revision,
                        text,
                    }
                    | Reply::ReplacementSubmitted {
                        submission: draft,
                        revision,
                        text,
                    } => {
                        validate_submitted_draft(*revision, text)?;
                        w.u8(if matches!(reply, Reply::DraftSubmitted { .. }) {
                            12
                        } else {
                            17
                        });
                        w.uuid(draft.0);
                        w.u32(*revision);
                        w.text(text);
                    }
                    Reply::DraftPreserved => w.u8(13),
                    Reply::DraftCleared => w.u8(14),
                    Reply::TextInserted => w.u8(15),
                    Reply::TextRemoved => w.u8(16),
                    Reply::PendingShown => w.u8(19),
                    Reply::PreviousInk(rects) => {
                        if rects.len() > MAX_INK_RECTS {
                            return Err(ProtocolError::TooLarge);
                        }
                        w.u8(18);
                        w.u16(rects.len() as u16);
                        for rect in rects {
                            w.ink_rect(*rect)?;
                        }
                    }
                }
            }
        }
        let bound = if matches!(
            &self.message,
            Message::Response {
                reply: Reply::Captured(_) | Reply::VisualCaptured(_),
                ..
            }
        ) {
            MAX_CAPTURE_FRAME
        } else {
            MAX_FRAME
        };
        if w.0.len() > bound {
            return Err(ProtocolError::TooLarge);
        }
        let mut bytes = (w.0.len() as u32).to_be_bytes().to_vec();
        bytes.extend(w.0);
        Ok(bytes)
    }

    /// Decode one payload, without the length prefix. Reject trailing bytes.
    pub fn decode(payload: &[u8]) -> Result<Self> {
        Self::decode_revision(payload, PROTOCOL_REVISION)
    }
    fn decode_revision(payload: &[u8], revision: u16) -> Result<Self> {
        if payload.len() > MAX_CAPTURE_FRAME || (revision < 3 && payload.len() > MAX_FRAME) {
            return Err(ProtocolError::TooLarge);
        }
        let mut r = Reader(payload);
        if &r.take::<4>()? != MAGIC {
            return Err(ProtocolError::Malformed);
        }
        if r.u16()? != revision {
            return Err(ProtocolError::UnsupportedVersion);
        }
        let runtime = RuntimeIdentity {
            profile_sha256: r.take()?,
            executable_sha256: r.take()?,
            adapter_sha256: r.take()?,
            boot: r.uuid()?,
            pid: r.u32()?,
            start_ticks: r.u64()?,
            activation: r.uuid()?,
        };
        runtime.validate()?;
        let scope = ConnectionIdentity {
            runtime,
            connection: r.uuid()?,
            server_nonce: {
                let bytes = r.take::<16>()?;
                (bytes != [0; 16]).then_some(Uuid(bytes))
            },
        };
        let sequence = r.u64()?;
        let operation = OperationId(r.uuid()?);
        let message = match r.u8()? {
            0 => Message::Hello,
            1 => Message::Ready,
            2 => Message::Request(match r.u8()? {
                #[cfg(feature = "development-native-close")]
                7 if revision >= 4 => Command::CloseOrdinary(r.facts()?),
                #[cfg(feature = "development-native-close")]
                9 if revision >= 4 => Command::ReopenFixture(r.facts()?),
                #[cfg(feature = "development-native-close")]
                8 if revision >= 4 => Command::ObserveClosed,
                kind @ (10 | 14 | 17 | 18) if revision >= 4 => {
                    let binding = DraftBinding {
                        page: r.page()?,
                        key_combination: r.u32()?,
                        commit: r.text(32)?,
                        before: r.text(60_000)?,
                        after: r.text(60_000)?,
                    };
                    binding.validate()?;
                    match kind {
                        14 => {
                            let span = r.u16()?..r.u16()?;
                            binding.replaced_text(&span)?;
                            Command::WaitForDraftOrReplacement { binding, span }
                        }
                        17 => Command::WaitForDraftWithProgress(binding),
                        18 => Command::WaitForDraftWithHint(binding),
                        _ => Command::WaitForDraft(binding),
                    }
                }
                11 if revision >= 4 => Command::AcknowledgeDraft {
                    draft: OperationId(r.uuid()?),
                    retained: match r.u8()? {
                        0 => false,
                        1 => true,
                        _ => return Err(ProtocolError::Malformed),
                    },
                },
                kind @ (12 | 13) if revision >= 4 => {
                    let span = TextSpan {
                        page: r.page()?,
                        before: r.text(60_000)?,
                        after: r.text(60_000)?,
                        text: r.text(16_384)?,
                    };
                    span.validate()?;
                    if kind == 12 {
                        Command::InsertText(span)
                    } else {
                        Command::RemoveText(span)
                    }
                }
                0 => Command::Observe,
                6 if revision >= 4 => Command::CaptureVisual,
                16 if revision >= 4 => Command::ShowPending(r.page()?),
                15 if revision >= 4 => {
                    let selected = r.page()?;
                    let previous = r.uuid()?;
                    if selected.page == previous {
                        return Err(ProtocolError::InvalidIdentity);
                    }
                    Command::InspectPreviousInk {
                        selected,
                        previous,
                        region: r.ink_rect()?,
                    }
                }
                5 if revision >= 3 => {
                    let expected = r.facts()?;
                    if expected.order.len() > capture_order_limit(revision) {
                        return Err(ProtocolError::InvalidOrder);
                    }
                    Command::CaptureSource(expected)
                }
                tag @ (1 | 2) => {
                    let value = InsertAfter {
                        source: r.facts()?,
                        target: r.uuid()?,
                    };
                    value.validate()?;
                    if tag == 1 && value.source.order.len() == MAX_PAGES {
                        return Err(ProtocolError::InvalidOrder);
                    }
                    if tag == 1 {
                        Command::InsertAfter(value)
                    } else {
                        Command::Reconcile(value)
                    }
                }
                tag @ (3 | 4) if revision >= 2 => {
                    let value = SelectAdjacent {
                        expected: r.facts()?,
                        target: r.uuid()?,
                    };
                    value.validate()?;
                    if tag == 3 {
                        Command::SelectAdjacent(value)
                    } else {
                        Command::ReconcileSelection(value)
                    }
                }
                _ => return Err(ProtocolError::Malformed),
            }),
            3 => {
                let request_sha256 = r.take()?;
                let reply = match r.u8()? {
                    #[cfg(feature = "development-native-close")]
                    9 if revision >= 4 => Reply::OrdinaryCloseDispatched,
                    #[cfg(feature = "development-native-close")]
                    11 if revision >= 4 => Reply::FixtureReopenDispatched,
                    #[cfg(feature = "development-native-close")]
                    10 if revision >= 4 => Reply::ClosedObserved,
                    kind @ (12 | 17) if revision >= 4 => {
                        let draft = OperationId(r.uuid()?);
                        let revision = r.u32()?;
                        let text = r.text(4096)?;
                        validate_submitted_draft(revision, &text)?;
                        if kind == 17 {
                            Reply::ReplacementSubmitted {
                                submission: draft,
                                revision,
                                text,
                            }
                        } else {
                            Reply::DraftSubmitted {
                                draft,
                                revision,
                                text,
                            }
                        }
                    }
                    13 if revision >= 4 => Reply::DraftPreserved,
                    14 if revision >= 4 => Reply::DraftCleared,
                    15 if revision >= 4 => Reply::TextInserted,
                    16 if revision >= 4 => Reply::TextRemoved,
                    19 if revision >= 4 => Reply::PendingShown,
                    18 if revision >= 4 => {
                        let count = usize::from(r.u16()?);
                        if count > MAX_INK_RECTS {
                            return Err(ProtocolError::TooLarge);
                        }
                        Reply::PreviousInk((0..count).map(|_| r.ink_rect()).collect::<Result<_>>()?)
                    }
                    0 => Reply::Observed(r.facts()?),
                    8 if revision >= 4 => {
                        let dimensions = [r.u32()?, r.u32()?];
                        let dpr = f64::from_bits(r.u64()?);
                        if r.u8()? != 2 {
                            return Err(ProtocolError::InvalidImage);
                        }
                        let sha256 = r.take()?;
                        let count = r.u32()? as usize;
                        if count > MAX_CAPTURE_PNG {
                            return Err(ProtocolError::TooLarge);
                        }
                        if count != r.0.len() {
                            return Err(ProtocolError::Malformed);
                        }
                        let png = r.0.to_vec();
                        r.0 = &[];
                        Reply::VisualCaptured(HistoricalVisual::new(dimensions, dpr, png, sha256)?)
                    }
                    7 if revision >= 3 => {
                        let before = r.facts()?;
                        let after = r.facts()?;
                        if before.order().len() > capture_order_limit(revision)
                            || after.order().len() > capture_order_limit(revision)
                        {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        let dimensions = [r.u32()?, r.u32()?];
                        let dpr = f64::from_bits(r.u64()?);
                        if r.u8()? != 1 {
                            return Err(ProtocolError::InvalidImage);
                        }
                        let sha256 = r.take()?;
                        let count = r.u32()? as usize;
                        if count > MAX_CAPTURE_PNG {
                            return Err(ProtocolError::TooLarge);
                        }
                        if count != r.0.len() {
                            return Err(ProtocolError::Malformed);
                        }
                        let png = r.0.to_vec();
                        r.0 = &[];
                        Reply::Captured(HistoricalCapture::new(
                            before, after, dimensions, dpr, png, sha256,
                        )?)
                    }
                    1 => {
                        let target = r.page()?;
                        let after_order = r.order()?;
                        if !after_order.contains(&target.page) {
                            return Err(ProtocolError::InvalidOrder);
                        }
                        Reply::InsertionObserved {
                            target,
                            after_order,
                        }
                    }
                    2 => Reply::Reconciled {
                        current: r.facts()?,
                        target_present: match r.u8()? {
                            0 => false,
                            1 => true,
                            _ => return Err(ProtocolError::Malformed),
                        },
                    },
                    3 => Reply::Rejected(match r.u8()? {
                        0 => Rejection::Unsupported,
                        1 => Rejection::BeforeDispatch,
                        2 => Rejection::ExecutorBeforeMutation,
                        3 => Rejection::UnknownIdentity,
                        4 => Rejection::Capacity,
                        _ => return Err(ProtocolError::Malformed),
                    }),
                    4 => Reply::Indeterminate,
                    5 if revision >= 2 => Reply::TargetObserved(r.facts()?),
                    6 if revision >= 2 => Reply::SelectionReconciled {
                        current: r.facts()?,
                        target_present: match r.u8()? {
                            0 => false,
                            1 => true,
                            _ => return Err(ProtocolError::Malformed),
                        },
                    },
                    _ => return Err(ProtocolError::Malformed),
                };
                Message::Response {
                    request_sha256,
                    reply,
                }
            }
            _ => return Err(ProtocolError::Malformed),
        };
        if !r.0.is_empty() || matches!(message, Message::Hello | Message::Ready) != (sequence == 0)
        {
            return Err(ProtocolError::Malformed);
        }
        if matches!(message, Message::Hello) != scope.server_nonce.is_none() {
            return Err(ProtocolError::InvalidIdentity);
        }
        if payload.len() > MAX_FRAME
            && !matches!(
                &message,
                Message::Response {
                    reply: Reply::Captured(_) | Reply::VisualCaptured(_),
                    ..
                }
            )
        {
            return Err(ProtocolError::TooLarge);
        }
        Ok(Self {
            scope,
            sequence,
            operation,
            message,
        })
    }

    pub fn fingerprint(&self) -> Result<[u8; 32]> {
        Ok(Sha256::digest(self.encode()?).into())
    }
}

struct Writer(Vec<u8>);
impl Writer {
    fn u8(&mut self, v: u8) {
        self.0.push(v);
    }
    fn u16(&mut self, v: u16) {
        self.0.extend(v.to_be_bytes());
    }
    fn u32(&mut self, v: u32) {
        self.0.extend(v.to_be_bytes());
    }
    fn u64(&mut self, v: u64) {
        self.0.extend(v.to_be_bytes());
    }
    fn uuid(&mut self, v: Uuid) {
        self.0.extend(v.as_bytes());
    }
    fn page(&mut self, v: PageKey) {
        self.uuid(v.document);
        self.uuid(v.page);
    }
    fn ink_rect(&mut self, rect: InkRect) -> Result<()> {
        rect.validate()?;
        self.u16(rect.x);
        self.u16(rect.y);
        self.u16(rect.width);
        self.u16(rect.height);
        Ok(())
    }
    fn order(&mut self, v: &[Uuid]) {
        self.u16(v.len() as u16);
        for id in v {
            self.uuid(*id);
        }
    }
    fn text(&mut self, value: &str) {
        self.u16(value.len() as u16);
        self.0.extend(value.as_bytes());
    }
    fn facts(&mut self, v: &ReaderFacts) {
        self.page(v.page);
        self.order(&v.order);
    }
}
struct Reader<'a>(&'a [u8]);
impl Reader<'_> {
    fn take<const N: usize>(&mut self) -> Result<[u8; N]> {
        if self.0.len() < N {
            return Err(ProtocolError::Malformed);
        }
        let (value, remaining) = self.0.split_at(N);
        self.0 = remaining;
        Ok(value.try_into().unwrap())
    }
    fn u8(&mut self) -> Result<u8> {
        Ok(self.take::<1>()?[0])
    }
    fn u16(&mut self) -> Result<u16> {
        Ok(u16::from_be_bytes(self.take()?))
    }
    fn u32(&mut self) -> Result<u32> {
        Ok(u32::from_be_bytes(self.take()?))
    }
    fn u64(&mut self) -> Result<u64> {
        Ok(u64::from_be_bytes(self.take()?))
    }
    fn uuid(&mut self) -> Result<Uuid> {
        let bytes = self.take()?;
        if bytes == [0; 16] {
            return Err(ProtocolError::InvalidIdentity);
        }
        Ok(Uuid(bytes))
    }
    fn page(&mut self) -> Result<PageKey> {
        Ok(PageKey {
            document: self.uuid()?,
            page: self.uuid()?,
        })
    }
    fn ink_rect(&mut self) -> Result<InkRect> {
        let rect = InkRect {
            x: self.u16()?,
            y: self.u16()?,
            width: self.u16()?,
            height: self.u16()?,
        };
        rect.validate()?;
        Ok(rect)
    }
    fn order(&mut self) -> Result<Vec<Uuid>> {
        let count = usize::from(self.u16()?);
        if count == 0 || count > MAX_PAGES || count > self.0.len() / 16 {
            return Err(ProtocolError::InvalidOrder);
        }
        let order: Vec<_> = (0..count).map(|_| self.uuid()).collect::<Result<_>>()?;
        validate_order(&order)?;
        Ok(order)
    }
    fn text(&mut self, max_bytes: usize) -> Result<String> {
        let len = usize::from(self.u16()?);
        if len > max_bytes {
            return Err(ProtocolError::TooLarge);
        }
        let (bytes, remaining) = self
            .0
            .split_at_checked(len)
            .ok_or(ProtocolError::Malformed)?;
        let text = std::str::from_utf8(bytes).map_err(|_| ProtocolError::Malformed)?;
        self.0 = remaining;
        Ok(text.to_owned())
    }
    fn facts(&mut self) -> Result<ReaderFacts> {
        ReaderFacts::new(self.page()?, self.order()?)
    }
}

/// Incremental decoder with a fixed memory bound even if fed an enormous slice.
/// A malformed stream is permanently poisoned; it cannot resynchronize/replay.
#[derive(Default)]
pub struct Decoder {
    bytes: Vec<u8>,
    poisoned: bool,
}
impl Decoder {
    /// Consume at most one frame. Caller retains the remainder of the input.
    pub fn feed(&mut self, input: &[u8]) -> Result<(usize, Option<Frame>)> {
        if self.poisoned {
            return Err(ProtocolError::Closed);
        }
        let result = self.feed_inner(input);
        if result.is_err() {
            self.poisoned = true;
            self.bytes.clear();
        }
        result
    }
    fn feed_inner(&mut self, input: &[u8]) -> Result<(usize, Option<Frame>)> {
        let mut used = 0;
        if self.bytes.len() < 4 {
            let n = (4 - self.bytes.len()).min(input.len());
            self.bytes.extend_from_slice(&input[..n]);
            used += n;
            if self.bytes.len() < 4 {
                return Ok((used, None));
            }
        }
        let size = u32::from_be_bytes(self.bytes[..4].try_into().unwrap()) as usize;
        if size > MAX_CAPTURE_FRAME {
            return Err(ProtocolError::TooLarge);
        }
        if size == 0 {
            return Err(ProtocolError::Malformed);
        }
        let n = (4 + size - self.bytes.len()).min(input.len() - used);
        self.bytes.extend_from_slice(&input[used..used + n]);
        used += n;
        if self.bytes.len() != 4 + size {
            return Ok((used, None));
        }
        let frame = Frame::decode(&self.bytes[4..])?;
        self.bytes.clear();
        Ok((used, Some(frame)))
    }
    /// EOF never produces a frame; it invalidates this decoder permanently.
    pub fn close(&mut self) {
        self.poisoned = true;
        self.bytes.clear();
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum LostRequest {
    /// No unanswered mutation on this connection. Earlier observed mutations
    /// and their persistence/binding journal obligations are not undone.
    NoPendingMutation,
    Indeterminate {
        operation: OperationId,
        request_sha256: [u8; 32],
    },
}

/// Client-side correspondence. There is deliberately no automatic reconnect or
/// retry. Only one pending operation is retained, independent of session length.
pub struct Session {
    scope: ConnectionIdentity,
    handshake_operation: OperationId,
    ready: bool,
    closed: bool,
    sequence: u64,
    pending: Option<(Frame, [u8; 32])>,
    offered_draft: Option<OperationId>,
    terminal_loss: LostRequest,
}
impl Session {
    pub fn new(scope: ConnectionIdentity, handshake_operation: OperationId) -> Result<Self> {
        scope.runtime.validate()?;
        if scope.server_nonce.is_some() {
            return Err(ProtocolError::InvalidIdentity);
        }
        Ok(Self {
            scope,
            handshake_operation,
            ready: false,
            closed: false,
            sequence: 0,
            pending: None,
            offered_draft: None,
            terminal_loss: LostRequest::NoPendingMutation,
        })
    }
    pub fn hello(&self) -> Result<Frame> {
        if self.closed || self.ready {
            return Err(ProtocolError::Closed);
        }
        Ok(Frame {
            scope: self.scope.clone(),
            sequence: 0,
            operation: self.handshake_operation,
            message: Message::Hello,
        })
    }
    pub fn accept_ready(&mut self, frame: &Frame) -> Result<()> {
        if self.closed || self.ready {
            return Err(ProtocolError::Closed);
        }
        let mut expected = self.scope.clone();
        expected.server_nonce = frame.scope.server_nonce;
        if frame.scope != expected {
            return Err(ProtocolError::WrongScope);
        }
        if frame.sequence != 0
            || frame.operation != self.handshake_operation
            || frame.message != Message::Ready
        {
            return Err(ProtocolError::WrongResponse);
        }
        if frame.scope.server_nonce.is_none() {
            return Err(ProtocolError::InvalidIdentity);
        }
        self.scope = expected;
        self.ready = true;
        Ok(())
    }
    /// Call immediately before the first transport write, AFTER journal persist.
    /// Once returned, even zero/partial write failure is conservatively unknown
    /// for mutation. The caller must not invoke this again to retry that request.
    pub fn begin(&mut self, operation: OperationId, command: Command) -> Result<Frame> {
        let frame = match self.prepare(operation, command) {
            Err(ProtocolError::SequenceExhausted) => {
                self.closed = true;
                return Err(ProtocolError::SequenceExhausted);
            }
            result => result?,
        };
        let digest = frame.fingerprint()?;
        if matches!(
            &frame.message,
            Message::Request(Command::AcknowledgeDraft { .. })
        ) {
            self.offered_draft = None;
        }
        self.sequence = frame.sequence;
        self.pending = Some((frame.clone(), digest));
        Ok(frame)
    }
    /// Preview the exact next request for durable journaling. No sequence is
    /// consumed and no operation becomes pending until `begin` is called.
    pub fn prepare(&self, operation: OperationId, command: Command) -> Result<Frame> {
        if self.closed || !self.ready {
            return Err(ProtocolError::Closed);
        }
        if self.pending.is_some() {
            return Err(ProtocolError::Busy);
        }
        match &command {
            Command::WaitForDraft(_)
            | Command::WaitForDraftWithProgress(_)
            | Command::WaitForDraftWithHint(_)
            | Command::WaitForDraftOrReplacement { .. }
            | Command::InsertText(_)
            | Command::RemoveText(_)
                if self.offered_draft.is_some() =>
            {
                return Err(ProtocolError::Busy);
            }
            Command::AcknowledgeDraft { draft, .. } if self.offered_draft != Some(*draft) => {
                return Err(ProtocolError::WrongResponse);
            }
            _ => {}
        }
        let Some(sequence) = self.sequence.checked_add(1) else {
            return Err(ProtocolError::SequenceExhausted);
        };
        let frame = Frame {
            scope: self.scope.clone(),
            sequence,
            operation,
            message: Message::Request(command),
        };
        frame.encode()?;
        Ok(frame)
    }
    #[cfg(target_os = "linux")]
    fn waiting_for_draft(&self) -> bool {
        self.pending.as_ref().is_some_and(|(frame, _)| {
            matches!(
                &frame.message,
                Message::Request(
                    Command::WaitForDraft(_)
                        | Command::WaitForDraftWithProgress(_)
                        | Command::WaitForDraftWithHint(_)
                        | Command::WaitForDraftOrReplacement { .. }
                )
            )
        })
    }
    /// A mismatch retains pending ambiguity; it cannot consume the operation.
    pub fn complete(&mut self, frame: &Frame) -> Result<Reply> {
        self.accept_response(frame).cloned()
    }

    fn accept_response<'a>(&mut self, frame: &'a Frame) -> Result<&'a Reply> {
        if self.closed || !self.ready {
            return Err(ProtocolError::Closed);
        }
        if frame.scope != self.scope {
            return Err(ProtocolError::WrongScope);
        }
        let Some((request, digest)) = &self.pending else {
            return Err(ProtocolError::WrongResponse);
        };
        let Message::Response {
            request_sha256,
            reply,
        } = &frame.message
        else {
            return Err(ProtocolError::WrongResponse);
        };
        if frame.sequence != request.sequence
            || frame.operation != request.operation
            || request_sha256 != digest
        {
            return Err(ProtocolError::WrongResponse);
        }
        let Message::Request(command) = &request.message else {
            unreachable!()
        };
        let valid = match (command, reply) {
            #[cfg(feature = "development-native-close")]
            (Command::CloseOrdinary(_), Reply::OrdinaryCloseDispatched) => true,
            #[cfg(feature = "development-native-close")]
            (Command::ReopenFixture(_), Reply::FixtureReopenDispatched) => true,
            #[cfg(feature = "development-native-close")]
            (Command::ObserveClosed, Reply::ClosedObserved) => true,
            (Command::Observe, Reply::Observed(_)) => true,
            (Command::CaptureVisual, Reply::VisualCaptured(_)) => true,
            (Command::ShowPending(_), Reply::PendingShown) => true,
            (Command::InspectPreviousInk { region, .. }, Reply::PreviousInk(rects)) => {
                rects.len() <= MAX_INK_RECTS
                    && rects
                        .iter()
                        .all(|rect| rect.validate().is_ok() && rect.intersects(*region))
            }
            (Command::CaptureSource(expected), Reply::Captured(capture)) => {
                capture.before() == expected && capture.after() == expected
            }
            (
                Command::InsertAfter(value),
                Reply::InsertionObserved {
                    target,
                    after_order,
                },
            ) => {
                target.page == value.target
                    && crate::navigation::inserted_successor(
                        value.source.page(),
                        value.source.order(),
                        target.document,
                        after_order,
                    ) == Some(*target)
            }
            (
                Command::Reconcile(value),
                Reply::Reconciled {
                    current,
                    target_present,
                },
            ) => {
                current.page.document == value.source.page.document
                    && *target_present == current.order.contains(&value.target)
            }
            (Command::SelectAdjacent(value), Reply::TargetObserved(current)) => {
                current.page.document == value.expected.page.document
                    && current.page.page == value.target
                    && current.order == value.expected.order
            }
            (
                Command::ReconcileSelection(value),
                Reply::SelectionReconciled {
                    current,
                    target_present,
                },
            ) => {
                current.page.document == value.expected.page.document
                    && *target_present == current.order.contains(&value.target)
            }
            (Command::InsertText(_), Reply::TextInserted)
            | (Command::RemoveText(_), Reply::TextRemoved) => true,
            (
                Command::WaitForDraft(_)
                | Command::WaitForDraftWithProgress(_)
                | Command::WaitForDraftWithHint(_)
                | Command::WaitForDraftOrReplacement { .. },
                Reply::DraftSubmitted { revision, text, .. },
            ) => {
                validate_submitted_draft(*revision, text)?;
                true
            }
            (
                Command::WaitForDraftOrReplacement { binding, span },
                Reply::ReplacementSubmitted { revision, text, .. },
            ) => {
                validate_submitted_draft(*revision, text)?;
                binding.replaced_text(span)? != text
            }
            (Command::AcknowledgeDraft { .. }, Reply::DraftPreserved)
            | (Command::AcknowledgeDraft { retained: true, .. }, Reply::DraftCleared) => true,
            (
                Command::WaitForDraft(_)
                | Command::WaitForDraftWithProgress(_)
                | Command::WaitForDraftWithHint(_)
                | Command::WaitForDraftOrReplacement { .. }
                | Command::AcknowledgeDraft {
                    retained: false, ..
                },
                Reply::Indeterminate,
            ) => false,
            (_, Reply::Rejected(_) | Reply::Indeterminate) => true,
            _ => false,
        };
        if !valid {
            return Err(ProtocolError::WrongResponse);
        }
        if command.is_effectful() && *reply == Reply::Indeterminate {
            self.close();
            return Ok(reply);
        }
        if let Reply::DraftSubmitted { draft, .. } = reply {
            self.offered_draft = Some(*draft);
        }
        self.pending = None;
        Ok(reply)
    }
    /// Local logical retirement. This does not cancel a native worker or reclaim
    /// its owners. Close the transport; late replies cannot restore this session.
    pub fn close(&mut self) -> LostRequest {
        if self.closed {
            return self.terminal_loss.clone();
        }
        self.closed = true;
        self.offered_draft = None;
        self.terminal_loss = match self.pending.take() {
            Some((
                Frame {
                    operation,
                    message: Message::Request(command),
                    ..
                },
                request_sha256,
            )) if command.is_effectful() => LostRequest::Indeterminate {
                operation,
                request_sha256,
            },
            _ => LostRequest::NoPendingMutation,
        };
        self.terminal_loss.clone()
    }
}

#[cfg(test)]
mod session_limits {
    use super::*;

    #[test]
    fn exhausted_sequence_closes_instead_of_wrapping() {
        let uuid = Uuid([1; 16]);
        let runtime = RuntimeIdentity {
            profile_sha256: [1; 32],
            executable_sha256: [2; 32],
            adapter_sha256: [3; 32],
            boot: uuid,
            pid: 1,
            start_ticks: 1,
            activation: uuid,
        };
        let mut session = Session::new(
            ConnectionIdentity {
                runtime,
                connection: uuid,
                server_nonce: None,
            },
            OperationId(uuid),
        )
        .unwrap();
        let mut ready = session.hello().unwrap();
        ready.message = Message::Ready;
        ready.scope.server_nonce = Some(Uuid([2; 16]));
        session.accept_ready(&ready).unwrap();
        session.sequence = u64::MAX;
        assert_eq!(
            session.begin(OperationId(uuid), Command::Observe),
            Err(ProtocolError::SequenceExhausted)
        );
        assert_eq!(
            session.begin(OperationId(uuid), Command::Observe),
            Err(ProtocolError::Closed)
        );
        assert_eq!(session.close(), LostRequest::NoPendingMutation);
    }
}
