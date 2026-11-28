# Solve a Bombe Puzzle {#bombe_walkthrough}

Use one 55-letter message to see how a longer crib and a known position narrow a Bombe search. Here, you already know some of the machine settings and expect the message to open with `CHE`.

## Run the Puzzle in the Workbench

1. Start Enigma with `mise run run`. Open **Decipher → Bombe search** and paste this into **Ciphertext**.

   ```text
   JLZLL JBGVR JBBXP SIEBT ALQGZ ELZKJ ZKLCH BBOSW QCCEQ LHYVJ SPCPH
   ```

2. Set the rings to `03 02 05` from left to right. Select **I–III fixed** and **Refl. B**. Choose **Known board** and enter `AZ BY CR`. Enter `CHE` as the crib and `1` as its position.
3. Click **Run search**. The completed search checks 17,576 settings and finds three matches. Use **Previous** and **Next** to compare their starting windows. `BEY` and `CFY` give the same preview, which starts `CHECHFM`. The `MCK` preview starts `CHECKTHE`. A match with a short crib is a candidate for the full message.
4. Replace `CHE` with the 41-letter crib `CHECKTHEGAUGESBEFORETHEMORNINGSHIFTANDREC` and run again. The same 17,576 settings yield one match. To test partial plugboard knowledge, select **Known leads**, replace the pairs with `AZ` using **Ctrl+A** and paste, then rerun. The match now lists `AZ` under supplied leads and `BY CR` under inferred leads.
5. Select **Load key**, return to the Workbench, and put the puzzle ciphertext on the input tape. **Paste** appends to the tape, so clear any existing message first. Enigma uses the same operation in both directions, and the **Ciphertext** readout now displays the recovered message.

The recovered settings are rotors **I II III**, reflector **B**, starting windows **MCK**, rings **03 02 05**, and plugboard **AZ BY CR**. The plaintext reads “Check the gauges before the morning shift and record the readings.”

## Reproduce the Results in the CLI

From the repository root, build the CLI and set the shared inputs. The CLI defaults to fixed **I II III** and reflector **B**.

```sh
mise run bombe:build
bombe=./build/mise/EnigmaBombe
ciphertext=JLZLLJBGVRJBBXPSIEBTALQGZELZKJZKLCHBBOSWQCCEQLHYVJSPCPH
long_crib=CHECKTHEGAUGESBEFORETHEMORNINGSHIFTANDREC

# Short crib, pinned position, full plugboard
"$bombe" search --ciphertext "$ciphertext" --crib CHE --offset 1 \
  --rings 03,02,05 --plugs AZ,BY,CR

# Long crib, pinned position, full plugboard
"$bombe" search --ciphertext "$ciphertext" --crib "$long_crib" --offset 1 \
  --rings 03,02,05 --plugs AZ,BY,CR

# Long crib with just one supplied lead
"$bombe" search --ciphertext "$ciphertext" --crib "$long_crib" --offset 1 \
  --rings 03,02,05 --known-leads AZ

# Long crib across all orders of I, II, III and both reflectors
"$bombe" search --ciphertext "$ciphertext" --crib "$long_crib" --offset 1 \
  --rings 03,02,05 --known-leads AZ --rotors I-III --reflector both

# Short cribs with automatic position and the full plugboard
"$bombe" search --ciphertext "$ciphertext" --crib CHE \
  --rings 03,02,05 --plugs AZ,BY,CR
"$bombe" search --ciphertext "$ciphertext" --crib CH \
  --rings 03,02,05 --plugs AZ,BY,CR

# Replay the recovered key
"$bombe" decipher --ciphertext "$ciphertext" --start MCK \
  --rings 03,02,05 --plugs AZ,BY,CR
```

| Search | Viable positions | Settings checked | Outcome |
| --- | ---: | ---: | --- |
| `CHE` at position 1, known board | 1 of 1 | 17,576 | Complete, 3 matches |
| Long crib at position 1, known board | 1 of 1 | 17,576 | Complete, 1 match |
| Long crib at position 1, known lead `AZ` | 1 of 1 | 17,576 | Complete, 1 match |
| Long crib at position 1, known lead `AZ`, wider rotor and reflector scope | 1 of 1 | 210,912 | Complete, 1 match |
| `CHE` at any position, known board | 46 of 53 | 808,496 | Complete, 51 matches |
| `CH` at any position, known board | 48 of 54 | 67,609 | Result limit, 100 matches so far |

To repeat the scope comparisons in the desktop app, clear **Crib position** to use **Auto**, or select **I–III orders** and cycle the reflector to **B or C**. The wider rotor and reflector scope tests twelve combinations of rotor order and reflector. The capped `CH` search stops at 100 matches, with more settings left to check.
