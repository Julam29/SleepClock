const dgram = require('dgram');
const WebSocket = require('ws');
const express = require('express');

const wss = new WebSocket.Server({ port: 8080, host: '0.0.0.0' });
const udpServer = dgram.createSocket('udp4');
const udpClient = dgram.createSocket('udp4');

wss.on('connection', (ws) => {
    console.log('HTML Page connected!');

    ws.on('message', (message) => {
        try {
            const data = JSON.parse(message);
            console.log(`Web sent: ${data.action}`);

            const msgBuffer = Buffer.from(data.action);
            udpClient.send(msgBuffer, 8082, '127.0.0.1', (err) => {
                if (err) console.error("Error sending UDP to C:", err);
            });
        } catch (e) {
            console.error("Failed to parse Web message", e);
        }
    });
});

udpServer.on('error', (err) => {
    console.error(`UDP Server error:\n${err.stack}`);
    udpServer.close();
});

udpServer.on('message', (msg) => {
    const output = msg.toString().trim();
    wss.clients.forEach((client) => {
        if (client.readyState === WebSocket.OPEN) {
            client.send(JSON.stringify({ action: output }));
        }
    });
});

udpServer.bind(8081, '127.0.0.1', () => {
    console.log('UDP Server listening on http://192.168.7.2:3000/');
});

const app = express();
app.use(express.static('public'));
app.listen(3000, '0.0.0.0', () => {
    console.log('Web UI available on port 3000');
});
