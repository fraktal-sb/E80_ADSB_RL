# Stratux – Permanently Updating udev Rules with OverlayFS

This procedure updates the Stratux udev rules while the Overlay File System is disabled. It requires **two reboots**: one to boot without the overlay and one to boot with the overlay enabled again.

The procedure below is for updating `/etc/udev/rules.d/10-stratux.rules`, including the E80 device rules.

## 1. Stop Stratux and disable the overlay

On the Stratux Raspberry Pi, run:

```bash
sudo systemctl stop stratux
sudo overlayctl disable
sudo reboot
```

The first reboot is required so that the system starts with the overlay disabled.

## 2. Verify that the overlay is disabled

After the Raspberry Pi has restarted:

```bash
sudo overlayctl status
mount | grep -i overlay
```

Confirm that the status reports the overlay as disabled for the current/next boot as appropriate, and that there is no OverlayFS mount on `/`. If the overlay is still mounted, do not continue editing; check the overlay status first.

## 3. Update the udev rules

Edit the existing rules file:

```bash
sudo nano /etc/udev/rules.d/10-stratux.rules
```

Alternatively, copy a prepared rules file from the current directory:

```bash
sudo cp 10-stratux.rules /etc/udev/rules.d/10-stratux.rules
```

Save the file if using nano (Ctrl+O, Enter, Ctrl+X).

Reload the rules and ask udev to apply them:

```bash
sudo udevadm control --reload-rules
sudo udevadm trigger
```

Check that the E80 rule is present and that the device link exists:

```bash
grep -n -A2 -B2 'E80' /etc/udev/rules.d/10-stratux.rules
ls -l /dev/E80
```

Depending on the selected connection, `/dev/E80` should point to `/dev/ttyAMA0` (GPIO UART) or `/dev/ttyUSB0` (USB-UART).

## 4. Save the changes and re-enable the overlay

No intermediate reboot is needed after editing the rules. Save pending filesystem writes and enable the overlay for the next boot:

```bash
sudo sync
sudo overlayctl enable
sudo reboot
```

The second reboot starts Stratux with the overlay enabled again.

## 5. Verify the result

After the second reboot:

```bash
sudo overlayctl status
mount | grep -i overlay
grep -n -A2 -B2 'E80' /etc/udev/rules.d/10-stratux.rules
ls -l /dev/E80
```

Confirm that the overlay is enabled again, the E80 rules are still present, and `/dev/E80` points to the intended serial device.

## Notes

- Do not edit system files while the overlay is active if the changes must persist across reboots.
- Do not reboot between editing the rules and running `sudo overlayctl enable`; the changes are already on the writable root filesystem.
- This procedure is for persistent udev-rule changes. Replacing `stratuxrun` is a separate operation and is not required when only the udev rules are being changed.
- If the expected `/dev/E80` link is not created, check the rule syntax and device identity before re-enabling the overlay.
