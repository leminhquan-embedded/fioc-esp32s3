// Máy chủ tĩnh tối giản cho web app dashboard (không thư viện ngoài, chỉ cần Node.js).
// Chạy: node serve.js   rồi mở http://localhost:8080
// Chỉ nghe trên localhost; chỉ phục vụ file index.html cạnh file này.
const http = require("http");
const fs = require("fs");
const path = require("path");

const PORT = Number(process.env.PORT || 8080);
const FILE = path.join(__dirname, "index.html");

http.createServer((req, res) => {
  if (req.url.split("?")[0] !== "/" && req.url.split("?")[0] !== "/index.html") {
    res.writeHead(404, { "Content-Type": "text/plain; charset=utf-8" });
    res.end("Không có trang này");
    return;
  }
  fs.readFile(FILE, (err, data) => {
    if (err) { res.writeHead(500); res.end("Không đọc được index.html"); return; }
    res.writeHead(200, { "Content-Type": "text/html; charset=utf-8", "Cache-Control": "no-store" });
    res.end(data);
  });
}).listen(PORT, "127.0.0.1", () => console.log("Dashboard: http://localhost:" + PORT));
