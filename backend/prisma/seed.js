import "dotenv/config"
import { PrismaClient } from "@prisma/client"

const prisma = new PrismaClient();


const dispotivos_mac = [
    { mac: "", lugarId: 1},
    { mac: "", lugarId: 2},
    { mac: "", lugarId: 3},
    { mac: "", lugarId: 4},
    { mac: "", lugarId: 5},
    { mac: "", lugarId: 6},

];

const pisos = 2;
const por_piso = 3;



for (let nivel = 1; nivel <= pisos; nivel++) {
  for (let numero = 1; numero <= por_piso; numero++) {
    const id = (nivel - 1) * por_piso + numero;
    await prisma.lugar.upsert({
      where: { id },
      update: { nivel, numero },   
      create: { id, nivel, numero },
    });
  }
}

for (const d of dispotivos_mac) {
    await prisma.dispositivoSensor.upsert({
        where: { mac: d.mac},
        update: {lugarId: d.lugarId, activo: true},
        create: d,
    });
}

console.log("Seed Listo");
await prisma.$disconnect();

