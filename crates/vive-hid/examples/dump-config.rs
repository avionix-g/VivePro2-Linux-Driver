//! Prints the HMD's factory configuration JSON.
fn main() -> Result<(), vive_hid::Error> {
	println!("{}", vive_hid::ViveDevice::open_first()?.read_config_json()?);
	Ok(())
}
