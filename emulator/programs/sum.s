# 1 加到 10，結果放在 a0，應該是 55。
# sum.bin 是這個檔案組譯好的結果，可以直接給模擬器執行。
    li   a0, 0           # sum = 0
    li   t0, 1           # i = 1
    li   t1, 10
loop:
    blt  t1, t0, done    # 10 < i 就結束
    add  a0, a0, t0      # sum += i
    addi t0, t0, 1       # i++
    j    loop
done:
    ecall                # 結束，模擬器會印出 a0
