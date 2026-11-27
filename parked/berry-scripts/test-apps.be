import global
import uiutil
import App2048 as a0
import Breakout as a1
import CalcCientifica as a2
import CalcGraficadora as a3
import Camara as a4
import Chess as a5
import Clima as a6
import FlappyBird as a7
import GestorArchivos as a8
import GrabadoraVoz as a9
import Notas as a10
import Photos as a11
import Pong as a12
import ReproductorMusica as a13
import Seguridad as a14
import Settings as a15
import SistemaSolar as a16
import Snake as a17
import Supernova as a18
import SystemMonitor as a19
import Tetris as a20
import Tictactoe as a21
import TasasCambio as a22
import WifiRedes as a23

var mods = [a0,a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,a14,a15,a16,a17,a18,a19,a20,a21,a22,a23]
var nombres = ["App2048","Breakout","CalcCientifica","CalcGraficadora","Camara","Chess","Clima","FlappyBird","GestorArchivos","GrabadoraVoz","Notas","Photos","Pong","ReproductorMusica","Seguridad","Settings","SistemaSolar","Snake","Supernova","SystemMonitor","Tetris","Tictactoe","TasasCambio","WifiRedes"]
var ok = 0
var i = 0
while i < size(mods)
    print("probando ", nombres[i], "\n")
    var root = global.lv_obj_create(0)
    global.lv_set_size(root, 320, 480)
    mods[i].setup(root)
    mods[i].tick(0)
    mods[i].destroy()
    global.lv_obj_delete(root)
    print(nombres[i], " OK\n")
    ok = ok + 1
    i = i + 1
end
print("test-apps: ", str(ok), "/", str(size(mods)), " OK\n")
