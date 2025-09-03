#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <ctime>
using namespace std;

// Game state variables
bool onTopPlatform = false;  // false = bottom, true = top
bool isFlipping = false;
float flipProgress = 0.0f;
int gameSpeed = 2;
float cameraX = 0;
bool gameOver = false;

// Screen dimensions
const int SCREEN_WIDTH = 800;
const int SCREEN_HEIGHT = 600;
const int PLATFORM_HEIGHT = 60;
const int MIN_GAP_SIZE = 80;
const int MAX_GAP_SIZE = 90;
const int MIN_PLATFORM_LENGTH = 200;
const int MAX_PLATFORM_LENGTH = 400;

// Character properties
struct Character {
    float x, y;
    int width, height;
    bool facingRight;
} player;

// Platform segments
struct Platform {
    float startX, endX;
    bool isTop;
};

// Obstacles
struct Obstacle {
    float x, y;
    int radius;
    bool isTop;
};

vector<Platform> platforms;
vector<Obstacle> obstacles;

// DDA line drawing algorithm
void drawLineDDA(int x1, int y1, int x2, int y2, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_POINTS);
    
    int dx = x2 - x1;
    int dy = y2 - y1;
    int steps = max(abs(dx), abs(dy));
    
    if (steps == 0) {
        glVertex2i(x1, y1);
        glEnd();
        return;
    }
    
    float xinc = (float)dx / steps;
    float yinc = (float)dy / steps;
    
    float x = x1, y = y1;
    for (int i = 0; i <= steps; i++) {
        glVertex2i((int)(x + 0.5), (int)(y + 0.5));
        x += xinc;
        y += yinc;
    }
    glEnd();
}

// Bresenham circle algorithm for filled circles
void drawFilledCircle(int xc, int yc, int radius, float r, float g, float b) {
    glColor3f(r, g, b);
    
    // Fill circle by drawing horizontal lines
    for (int y = -radius; y <= radius; y++) {
        int x = (int)sqrt(radius * radius - y * y);
        for (int i = -x; i <= x; i++) {
            glBegin(GL_POINTS);
            glVertex2i(xc + i, yc + y);
            glEnd();
        }
    }
}

// Draw filled rectangle using horizontal lines
void drawFilledBox(int x1, int y1, int x2, int y2, float r, float g, float b) {
    // Ensure correct ordering
    if (x1 > x2) swap(x1, x2);
    if (y1 > y2) swap(y1, y2);
    
    glColor3f(r, g, b);
    
    // Fill rectangle line by line
    for (int y = y1; y <= y2; y++) {
        glBegin(GL_POINTS);
        for (int x = x1; x <= x2; x++) {
            glVertex2i(x, y);
        }
        glEnd();
    }
}

// Initialize game elements
void initGame() {
    // Initialize player
    player.x = 100;
    player.y = PLATFORM_HEIGHT + 10; // Start on bottom platform
    player.width = 20;
    player.height = 30;
    player.facingRight = true;
    
    // Clear existing platforms and obstacles
    platforms.clear();
    obstacles.clear();
    
    // Generate platforms ensuring there's always a way forward
    float currentX = 0;
    bool currentPlatformIsBottom = true; // Start on bottom
    
    // Start with a long safe platform on bottom
    platforms.push_back({currentX, currentX + 600, false});
    currentX += 600;
    
    for (int i = 0; i < 30; i++) {
        // Vary gap size between platforms
        int gapSize = MIN_GAP_SIZE + (rand() % (MAX_GAP_SIZE - MIN_GAP_SIZE + 1));
        
        // Vary platform length
        int platformLength = MIN_PLATFORM_LENGTH + (rand() % (MAX_PLATFORM_LENGTH - MIN_PLATFORM_LENGTH + 1));
        
        // IMPROVED: Create bridging platforms with proper overlap
        // The bridging platform should start BEFORE the gap and extend AFTER it
        
        float gapStart = currentX;
        float gapEnd = currentX + gapSize;
        
        // Calculate bridging platform bounds with generous overlap
        float bridgeStart = gapStart - 50;  // Start 50 pixels before the gap
        float bridgeEnd = gapEnd + 50;      // End 50 pixels after the gap
        
        // Ensure bridge platform doesn't start too early
        if (i == 0 && bridgeStart < currentX - 100) {
            bridgeStart = currentX - 100;
        }
        
        // Create platform on opposite side to bridge the gap
        if (currentPlatformIsBottom) {
            // Current is bottom, create top platform to bridge
            platforms.push_back({bridgeStart, bridgeEnd, true}); // Top platform
        } else {
            // Current is top, create bottom platform to bridge  
            platforms.push_back({bridgeStart, bridgeEnd, false}); // Bottom platform
        }
        
        // Move past the gap
        currentX = gapEnd;
        
        // Create the next main platform (on the opposite side from where we started)
        platforms.push_back({currentX, currentX + platformLength, !currentPlatformIsBottom});
        
        // Add obstacles occasionally (but ensure there's space to avoid them)
        if (i > 3 && rand() % 4 == 0) { // Skip first few platforms and add randomly
            bool obstacleOnTop = !currentPlatformIsBottom;
            float obstacleX = currentX + platformLength * 0.4f + (rand() % (int)(platformLength * 0.2f));
            float obstacleY = obstacleOnTop ? 
                SCREEN_HEIGHT - PLATFORM_HEIGHT - 25 : 
                PLATFORM_HEIGHT + 25;
            
            obstacles.push_back({obstacleX, obstacleY, 15, obstacleOnTop});
        }
        
        currentX += platformLength;
        currentPlatformIsBottom = !currentPlatformIsBottom; // Switch for next iteration
    }
}

// Check collision between player and obstacles
bool checkObstacleCollisions() {
    float playerCenterX = player.x + player.width / 2;
    float playerCenterY = player.y + player.height / 2;
    
    for (const auto& obs : obstacles) {
        // Only check obstacles on the same platform as the player
        if ((obs.isTop && onTopPlatform) || (!obs.isTop && !onTopPlatform)) {
            float dx = playerCenterX - obs.x;
            float dy = playerCenterY - obs.y;
            float distance = sqrt(dx * dx + dy * dy);
            
            // Check if player collides with obstacle (using combined radii)
            if (distance < obs.radius + 12) { // 12 is approximate player collision radius
                return true;
            }
        }
    }
    
    return false;
}

// Check if player is on a valid platform
bool isPlayerOnPlatform() {
    // Get player's horizontal position (center of character)
    float playerCenterX = player.x + player.width / 2;
    
    // Check if player is on any platform that matches their current gravity state
    for (const auto& plat : platforms) {
        // Only check platforms that match current gravity state
        if ((plat.isTop && onTopPlatform) || (!plat.isTop && !onTopPlatform)) {
            // Check if player is horizontally within platform bounds
            if (playerCenterX >= plat.startX && playerCenterX <= plat.endX) {
                return true; // Player is on a valid platform
            }
        }
    }
    
    return false; // Player is in a gap - should fall
}

void drawCharacter() {
    float drawX = player.x - cameraX;
    float drawY = player.y;
    
    // Apply flip animation if flipping
    if (isFlipping) {
        float targetY = onTopPlatform ? 
            SCREEN_HEIGHT - PLATFORM_HEIGHT - player.height - 10 : 
            PLATFORM_HEIGHT + 10;
        
        drawY = player.y + (targetY - player.y) * flipProgress;
    }
    
    // Character body (rectangle)
    drawFilledBox((int)drawX, (int)drawY, 
                  (int)(drawX + player.width), (int)(drawY + player.height),
                  0.2f, 0.2f, 1.0f);
    
    // Character head (circle)
    int headX = (int)(drawX + player.width / 2);
    int headY = onTopPlatform ? (int)drawY - 8 : (int)(drawY + player.height + 8);
    
    drawFilledCircle(headX, headY, 8, 1.0f, 0.8f, 0.6f);
    
    // Simple eyes
    glColor3f(0.0f, 0.0f, 0.0f);
    glBegin(GL_POINTS);
    glVertex2i(headX - 3, headY + (onTopPlatform ? -2 : 2));
    glVertex2i(headX + 3, headY + (onTopPlatform ? -2 : 2));
    glEnd();
}

void drawPlatforms() {
    for (const auto& plat : platforms) {
        float screenStartX = plat.startX - cameraX;
        float screenEndX = plat.endX - cameraX;
        
        // Only draw if visible on screen
        if (screenEndX >= -50 && screenStartX <= SCREEN_WIDTH + 50) {
            int y1, y2;
            if (plat.isTop) {
                y1 = SCREEN_HEIGHT - PLATFORM_HEIGHT;
                y2 = SCREEN_HEIGHT;
            } else {
                y1 = 0;
                y2 = PLATFORM_HEIGHT;
            }
            
            // Draw platform with darker brown color
            drawFilledBox((int)screenStartX, y1, (int)screenEndX, y2,
                          0.4f, 0.2f, 0.1f);
            
            // Draw grass/surface on top of bottom platforms or bottom of top platforms
            if (plat.isTop) {
                // Grass on bottom of top platform
                drawFilledBox((int)screenStartX, y1 - 3, (int)screenEndX, y1,
                              0.2f, 0.6f, 0.2f);
            } else {
                // Grass on top of bottom platform  
                drawFilledBox((int)screenStartX, y2, (int)screenEndX, y2 + 3,
                              0.2f, 0.6f, 0.2f);
            }
            
            // Platform edge lines for better visibility
            drawLineDDA((int)screenStartX, plat.isTop ? y1 : y2, 
                       (int)screenEndX, plat.isTop ? y1 : y2, 
                       0.6f, 0.4f, 0.2f);
        }
    }
}

void drawObstacles() {
    for (const auto& obs : obstacles) {
        float screenX = obs.x - cameraX;
        
        // Only draw if visible on screen
        if (screenX >= -50 && screenX <= SCREEN_WIDTH + 50) {
            drawFilledCircle((int)screenX, (int)obs.y, obs.radius,
                           1.0f, 0.0f, 0.0f); // Red obstacles
        }
    }
}

void drawBackground() {
    // Sky background - light blue gradient
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        float ratio = (float)y / SCREEN_HEIGHT;
        float r = 0.6f + 0.3f * ratio;  // Light blue to lighter blue
        float g = 0.8f + 0.2f * ratio;
        float b = 1.0f;
        
        glColor3f(r, g, b);
        glBegin(GL_POINTS);
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            glVertex2i(x, y);
        }
        glEnd();
    }
    
    // Draw some simple clouds for atmosphere
    int cloudY1 = SCREEN_HEIGHT * 0.7f;
    int cloudY2 = SCREEN_HEIGHT * 0.8f;
    
    // Cloud positions that scroll with camera
    for (int i = 0; i < 10; i++) {
        float cloudX = fmod((i * 200 - (int)cameraX * 0.3f), (SCREEN_WIDTH + 200));
        if (cloudX < 0) cloudX += SCREEN_WIDTH + 200;
        
        // Simple cloud shapes using circles
        drawFilledCircle((int)cloudX, cloudY1 + (i % 30), 25, 1.0f, 1.0f, 1.0f);
        drawFilledCircle((int)cloudX + 20, cloudY1 + (i % 30), 20, 1.0f, 1.0f, 1.0f);
        drawFilledCircle((int)cloudX - 15, cloudY1 + (i % 30), 18, 1.0f, 1.0f, 1.0f);
        
        if (i % 2 == 0) {
            drawFilledCircle((int)cloudX + 50, cloudY2 + ((i + 5) % 25), 22, 1.0f, 1.0f, 1.0f);
            drawFilledCircle((int)cloudX + 70, cloudY2 + ((i + 5) % 25), 18, 1.0f, 1.0f, 1.0f);
        }
    }
}

void drawUI() {
    if (gameOver) {
        // Draw game over text using simple patterns
        glColor3f(1.0f, 0.0f, 0.0f);
        
        // Simple "GAME OVER" using rectangles
        int centerX = SCREEN_WIDTH / 2;
        int centerY = SCREEN_HEIGHT / 2;
        
        drawFilledBox(centerX - 100, centerY - 20, centerX - 90, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 100, centerY - 20, centerX - 70, centerY - 10, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 100, centerY + 10, centerX - 80, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 80, centerY, centerX - 70, centerY + 10, 1.0f, 0.0f, 0.0f);
        
        drawFilledBox(centerX - 60, centerY - 20, centerX - 50, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 40, centerY - 20, centerX - 30, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 60, centerY + 10, centerX - 30, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 60, centerY, centerX - 30, centerY + 5, 1.0f, 0.0f, 0.0f);
        
        drawFilledBox(centerX - 20, centerY - 20, centerX - 10, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX, centerY - 20, centerX + 10, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX + 20, centerY - 20, centerX + 30, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX - 10, centerY + 10, centerX, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX + 10, centerY + 10, centerX + 20, centerY + 20, 1.0f, 0.0f, 0.0f);
        
        drawFilledBox(centerX + 40, centerY - 20, centerX + 50, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX + 40, centerY + 10, centerX + 70, centerY + 20, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX + 40, centerY - 5, centerX + 65, centerY + 5, 1.0f, 0.0f, 0.0f);
        drawFilledBox(centerX + 40, centerY - 20, centerX + 70, centerY - 10, 1.0f, 0.0f, 0.0f);
        
        // Simple restart instruction
        glColor3f(1.0f, 1.0f, 1.0f);
        drawFilledBox(centerX - 80, centerY - 50, centerX + 80, centerY - 40, 1.0f, 1.0f, 1.0f);
    }
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    
    if (!gameOver) {
        drawBackground();
        drawPlatforms();
        drawObstacles();
        drawCharacter();
    } else {
        // Dark background for game over
        drawFilledBox(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0.1f, 0.1f, 0.1f);
        drawUI();
    }
    
    glFlush();
}

void update(int value) {
    if (!gameOver) {
        // Update flip animation
        if (isFlipping) {
            flipProgress += 0.15f;
            if (flipProgress >= 1.0f) {
                flipProgress = 0.0f;
                isFlipping = false;
                
                // Update player position after flip
                player.y = onTopPlatform ? 
                    SCREEN_HEIGHT - PLATFORM_HEIGHT - player.height - 10 : 
                    PLATFORM_HEIGHT + 10;
            }
        }
        
        // Move character forward
        player.x += gameSpeed;
        
        // Move camera to follow character (keep character roughly in center-left of screen)
        cameraX = player.x - 150;
        
        // Check collisions ONLY when not flipping (to avoid false positives during animation)
        if (!isFlipping) {
            // Check obstacle collisions
            if (checkObstacleCollisions()) {
                gameOver = true;
            }
            
            // Check if player fell into a gap
            if (!isPlayerOnPlatform()) {
                gameOver = true;
            }
        }
    }
    
    glutPostRedisplay();
    glutTimerFunc(16, update, 0); // ~60 FPS
}

void keyboard(unsigned char key, int x, int y) {
    if (key == ' ' && !gameOver && !isFlipping) { // Spacebar to flip gravity
        onTopPlatform = !onTopPlatform;
        isFlipping = true;
        flipProgress = 0.0f;
    }
    
    if (key == 'r' && gameOver) { // R to restart
        gameOver = false;
        cameraX = 0;
        onTopPlatform = false;
        isFlipping = false;
        flipProgress = 0.0f;
        initGame();
    }
    
    if (key == 27) { // ESC to exit
        exit(0);
    }
}

void init() {
    glClearColor(0.0, 0.0, 0.0, 1.0);
    glPointSize(1.0);
    glMatrixMode(GL_PROJECTION);
    gluOrtho2D(0, SCREEN_WIDTH, 0, SCREEN_HEIGHT);
    
    // Seed random number generator
    srand(time(0));
    
    initGame();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_SINGLE | GLUT_RGB);
    glutInitWindowSize(SCREEN_WIDTH, SCREEN_HEIGHT);
    glutInitWindowPosition(100, 100);
    glutCreateWindow("Gravity Runner - Platform Gap Fixed");
    
    init();
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, update, 0);
    glutMainLoop();
    
    return 0;
}