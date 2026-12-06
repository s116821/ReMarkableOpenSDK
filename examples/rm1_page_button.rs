//! Print the side-button code selected by the ordinary SDK input planner.
use remarkable_open_sdk::navigation::LogicalDirection;
use remarkable_open_sdk::navigation::gesture::{
    NavigationInputPlan, Orientation, TabletModel, plan_navigation_input,
};

fn main() -> Result<(), &'static str> {
    let mut args = std::env::args_os().skip(1);
    let direction = match (
        args.next().as_deref().and_then(std::ffi::OsStr::to_str),
        args.next(),
    ) {
        (Some("next"), None) => LogicalDirection::Next,
        (Some("previous"), None) => LogicalDirection::Previous,
        _ => return Err("expected next or previous"),
    };
    let Ok(NavigationInputPlan::PageButton(key)) =
        plan_navigation_input(TabletModel::Remarkable1, Orientation::Portrait, direction)
    else {
        return Err("no RM1 side-button plan");
    };
    println!("{}", key.linux_key_code());
    Ok(())
}
