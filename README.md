# ❌⭕ TicTacToe3DS

🎮 **Platform:** Nintendo 3DS / 2DS | 💻 **Language:** C / citro2d | 📦 **Format:** `.cia`

**TicTacToe3DS** is an online Wi-Fi and solo Tic-Tac-Toe game for the Nintendo 3DS. Challenge a smart AI bot offline or connect over Wi-Fi to play against real opponents in real time!

---

## ✨ Features

* **Online Wi-Fi Multiplayer:** Connects to `irc.libera.chat` (`#tictactoe-3ds`) to match and play with another 3DS console or PC/mobile player in real time.
* **Solo Mode (`VS BOT`):** Smart built-in AI that blocks your winning lines and controls the center.
* **Touch Screen 3×3 Grid:** Tap any cell on the bottom screen (`320×240`) to place your **X** while watching the board on the top screen (`400×240`).
* **Custom Pixel Art Icon & Banner** on the 3DS HOME Menu.
* Runs smoothly at **60 FPS** on both Old 3DS/2DS and New 3DS/2DS.

---

## 🎮 Controls

| Input | Action |
| :--- | :--- |
| **Touch Grid (3×3)** | Place your red **X** on the selected cell |
| **REMATCH** (Touch) | Start a new round immediately |
| **MENU** (Touch) | Return to the mode selection screen |
| **Start** | Exit to HOME Menu |

---

## 🌐 Play From PC / Phone Against Your 3DS

1. Open **[Libera.Chat Webchat (#tictactoe-3ds)](https://libera.chat)** on your PC or phone.
2. Tap **PLAY ONLINE (WI-FI)** on your 3DS.
3. Reply **`TTT_ACCEPT`** in the webchat when you see `TTT_HELLO`, then send **`TTT_MOVE 0`** through **`TTT_MOVE 8`** (top-left `0` to bottom-right `8`) to make your moves!

---

## 📥 Installation (Nintendo 3DS with Luma3DS)

### Option A: Wireless Install via QR Code (FBI)
1. Ensure your 3DS is connected to Wi-Fi and open **FBI**.
2. Go to **Remote Install** > **Scan QR Code**.
3. Scan the QR code below (or from the **[Releases](../../releases/latest)** page) and confirm installation:

![FBI QR Code](../../releases/download/latest/qr.png)

### Option B: Manual Install via SD Card
1. Go to the **[Releases](../../releases/latest)** page and download **`TicTacToe3DS.cia`**.
2. Copy **`TicTacToe3DS.cia`** to your 3DS SD card (e.g. inside the `cias/` folder).
3. Open **FBI** on your 3DS, navigate to `SD` > `cias/`, select **`TicTacToe3DS.cia`**, and choose **Install and delete CIA**.

---

## 🛠️ Automated Cloud Build
Every commit automatically compiles the `.cia` file, custom Tic-Tac-Toe icon & banner, and QR code using **GitHub Actions**, **devkitARM**, **citro2d**, **bannertool**, and **makerom**.
