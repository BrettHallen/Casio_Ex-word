# XD-D4850 demo: connect, list, download and decrypt

Step-by-step pictures for the demo. Steps 1–6 are redrawn from the photos in `Images/`; steps 7–12 are Terminal sessions.
Orange boxes show what to select, press or type. Pages marked **NOT YET TESTED** haven't been run on the device or on a real add-in yet.
A printable copy of all twelve steps is in [XD-D4850_USB_Connection_Steps.pdf](XD-D4850_USB_Connection_Steps.pdf).

## Part 1: connect (tested)

1. Open the Library
   ![Step 1](Images/USB_steps/01_Library_key.png)
2. Select PC connection (パソコン接続)
   ![Step 2](Images/USB_steps/02_Library_screen.png)
3. Dismiss the caution screen (first time only)
   ![Step 3](Images/USB_steps/03_Caution_screen.png)
4. Plug in USB, then press 訳/決定
   ![Step 4](Images/USB_steps/04_PC_connection.png)
5. Dictionary is waiting for the Mac
   ![Step 5](Images/USB_steps/05_Waiting.png)
6. Connect from the Mac with `exword`
   ![Step 6](Images/USB_steps/06_Mac_connect.png)

## Part 2: list and download

7. Look around the internal memory (`list` tested; `setpath` not yet)
   ![Step 7](Images/USB_steps/07_Browse_files.png)
8. Download a file with `get` (not yet tested)
   ![Step 8](Images/USB_steps/08_Download_file.png)

## Part 3: add-in dictionaries and decryption

9. Unlock the add-in area: `dict reset` once, then `dict auth` (not yet tested)
   ![Step 9](Images/USB_steps/09_Auth_dict_list.png)
10. `dict decrypt <ID>`: download an installed add-in with the transfer XOR removed (not yet tested)
    ![Step 10](Images/USB_steps/10_Dict_decrypt.png)
11. Unpack an add-in installer on the Mac (not yet tested)
    ![Step 11](Images/USB_steps/11_Extract_CAB.png)
12. `exword_decrypt`: remove Casio's MDSR cipher with `ExwordLib.bin` (not yet tested on a real add-in)
    ![Step 12](Images/USB_steps/12_Exword_decrypt.png)

## Which decryption applies to which files

| Files | Encryption | Tool |
|---|---|---|
| Ordinary device files (`.inf`, `.wrk`, NOR dump) | None | `get` |
| `.htm`, `.bmp`, `.txt` of an add-in **installed on the dictionary** | 16-byte XOR applied by the device during transfer | `dict decrypt <ID>` in exword (libexword) |
| Data files of an **official add-in, unpacked from its installer CAB** | Casio MDSR cipher, keyed by `ExwordLib.bin` | `Library_Decryptor/exword_decrypt` |

The two decryption layers are separate: `dict decrypt` does not remove MDSR, and `exword_decrypt` does not remove the transfer XOR.

## Caveats

- Steps 2 and 3 assume you move the highlight with ▼. Touching the item may also work.
- `dict reset` deletes every installed add-in. It is safe on the empty XD-D4850, but check the Library first on any other unit (especially the XD-D5900 MED).
- The XD-D4850 has no add-ins installed, so step 10 has nothing to decrypt until one is installed.

SVG versions of each picture are next to the PNGs.
